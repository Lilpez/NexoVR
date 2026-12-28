/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * A ligacao com a ponte. Um app de PS5 nao pode escutar (bind devolve EACCES,
 * medido no 13.60), mas pode ligar para fora: ele chama o PC, e a cabeca volta
 * pela mesma ligacao. UDP primeiro; se ninguem responder, TCP, e assim por diante.
 * Do PC vem sempre 80 bytes ("FAN1", "FANC", "FANP" ou o "FANO" de resposta ao oi); daqui saem
 * 16 ("FANH" = oi, "FANR" = eco) ou 64 ("FANQ", ver cabeca.h). */
#include "cabeca.h"
#include "prazo.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define SEM_RESPOSTA_US 4000000
#define PRIMEIRA_US 2000000              /* ninguem respondeu ainda: tenta logo o outro caminho */
static const char *s_arquivo;
static uint32_t s_ip;
void cab_rede_ip(uint32_t ip) { if (ip) __atomic_store_n(&s_ip, ip, __ATOMIC_RELAXED); }
static pthread_mutex_t s_envio = PTHREAD_MUTEX_INITIALIZER;
static int s_fd = -1;                /* a ligacao viva; -1 = nenhuma */

void cab_quadro(const fan_quadro *q)
{
    uint8_t m[64] = {0};
    const uint32_t n = (uint32_t)q->quadro, seq = cab_seq_do_quadro(q->quat);
    cab_conferir_camada(q->previsto, q->quat, q->pos);
    memcpy(m, "FANQ", 4);
    memcpy(m + 4, &n, 4);
    memcpy(m + 8, &seq, 4);
    m[12] = fan_vibracao(0);
    m[13] = fan_vibracao(1);
    m[14] = q->formato;
    m[15] = q->inteira;
    float pos[3], quat[4];           /* a pagina fala no espaco do Quest, nao no do jogo */
    memcpy(pos, q->pos, 12);
    memcpy(quat, q->quat, 16);
    cab_volta(pos, quat);
    memcpy(m + 16, pos, 12);
    memcpy(m + 28, quat, 16);
    memcpy(m + 44, q->tan[0], 16);
    pthread_mutex_lock(&s_envio);
    if (s_fd >= 0)
        send(s_fd, m, sizeof m, MSG_NOSIGNAL | MSG_DONTWAIT);
    pthread_mutex_unlock(&s_envio);
}

static ssize_t mandar(int fd, const uint8_t r[16])
{
    pthread_mutex_lock(&s_envio);
    const ssize_t n = send(fd, r, 16, MSG_NOSIGNAL | MSG_DONTWAIT);   /* nunca espera: quem desenha usa a mesma trava */
    pthread_mutex_unlock(&s_envio);
    return n;
}

static void viva(int fd)
{
    pthread_mutex_lock(&s_envio);
    s_fd = fd;
    pthread_mutex_unlock(&s_envio);
}

static int endereco(struct sockaddr_in *a)
{
    memset(a, 0, sizeof *a);
    a->sin_family = AF_INET;
    a->sin_port = htons(CAB_PORTA);
    if (s_ip) {
        a->sin_addr.s_addr = s_ip;
        return 0;
    }
#ifdef CAB_SEM_ARQUIVO
    return -1;
#else
    char t[64] = {0};
    FILE *f = fopen(s_arquivo, "r");
    if (!f)
        return -1;
    const int leu = fgets(t, sizeof t, f) != NULL;
    fclose(f);
    t[strcspn(t, " \r\n")] = 0;
    return leu && inet_pton(AF_INET, t, &a->sin_addr) == 1 ? 0 : -1;
#endif
}

/* Uma ligacao inteira. Devolve quantas mensagens vieram. */
static unsigned conversar(const struct sockaddr_in *pc, int tcp, int anotar)
{
    const char *nome = tcp ? "TCP" : "UDP";
    unsigned vieram = 0;
    const int fd = socket(AF_INET, tcp ? SOCK_STREAM : SOCK_DGRAM, 0);
    if (fd < 0) {
        if (anotar)
            fan_host_log("rede: %s: socket erro %d", nome, errno);
        return 0;
    }
    if (prazo_ligar(fd, (const struct sockaddr *)pc, sizeof *pc, 1500) != 0) {
        if (anotar)
            fan_host_log("rede: %s: connect erro %d", nome, errno);
        close(fd);
        return 0;
    }
    const int sim = 1;
    if (tcp)
        setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &sim, sizeof sim);
    uint64_t ouvi = fan_host_now_us(), oi = 0;
    uint8_t b[CAB_BYTES * 8], r[16];
    size_t tem = 0;
    for (;;) {
        const uint64_t agora = fan_host_now_us();
        if (agora - ouvi > (vieram ? SEM_RESPOSTA_US : PRIMEIRA_US)) {
            if (anotar || vieram)
                fan_host_log("rede: %s: o PC nao responde", nome);
            break;
        }
        if (agora - oi >= (vieram ? 1000000u : 400000u)) {
            oi = agora;
            memset(r, 0, sizeof r);
            memcpy(r, "FANH", 4);
            if (mandar(fd, r) != 16 && anotar && !vieram)
                fan_host_log("rede: %s: send erro %d", nome, errno);
        }
        struct pollfd p = {.fd = fd, .events = POLLIN};
        const int rc = poll(&p, 1, 250);
        if (rc < 0) {
            fan_host_log("rede: %s: poll erro %d", nome, errno);
            break;
        }
        if (rc == 0)
            continue;
        const ssize_t n = recv(fd, b + tem, sizeof b - tem, 0);
        if (n <= 0) {
            if (!tcp && n < 0) {             /* a ponte ainda nao abriu: insiste ate o prazo */
                usleep(100 * 1000);
                continue;
            }
            if (anotar || vieram)
                fan_host_log("rede: %s: a ligacao caiu (%d)", nome, n < 0 ? errno : 0);
            break;
        }
        const uint64_t chegou = fan_host_now_us();
        tem += (size_t)n;
        size_t usado = 0;
        for (; tem - usado >= CAB_BYTES; usado += CAB_BYTES) {
            const uint8_t *m = b + usado;
            if (memcmp(m, "FAN", 3) != 0)
                continue;
            ouvi = chegou;
            if (!vieram++) {
                viva(fd);
                fan_host_log("rede: ligado ao PC por %s", nome);
            }
            if (m[3] == 'C')
                cab_controle(m, CAB_BYTES, chegou);
            else if (m[3] == 'P')
                cab_palms(m, CAB_BYTES, chegou);
            else if (m[3] == 'V')
                cab_por_visao(m, CAB_BYTES);
            else if (m[3] != 'O' && cab_pacote(m, CAB_BYTES, chegou, r))
                mandar(fd, r);
        }
        tem = tcp ? tem - usado : 0;
        memmove(b, b + usado, tem);
    }
    viva(-1);
    close(fd);
    return vieram;
}

static void *ligar(void *arg)
{
    (void)arg;
    int tcp = 0, sem_endereco = 0;
    for (unsigned n = 0;; n++) {
        struct sockaddr_in pc;
        /* o Quest no cabo do console: o residente atende aqui mesmo (residente/cabo.c); sem cabo, recusa na hora */
        memset(&pc, 0, sizeof pc);
        pc.sin_family = AF_INET;
        pc.sin_port = htons(CAB_PORTA);
        pc.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (conversar(&pc, 1, 0)) {
            fan_host_log("rede: era pelo CABO");
            continue;
        }
        if (endereco(&pc) != 0) {
            if (!sem_endereco++)
                fan_host_log("rede: sem o endereco do PC em %s", s_arquivo);
            sleep(2);
            continue;
        }
        if (!conversar(&pc, tcp, n < 6))     /* nao respondeu: o outro caminho */
            tcp = !tcp;
        usleep(500 * 1000);
    }
    return NULL;
}

int cab_rede_iniciar(const char *arquivo)
{
    s_arquivo = arquivo;
    pthread_t t;
    const int rc = pthread_create(&t, NULL, ligar, NULL);
    if (rc != 0) {
        fan_host_log("rede: pthread_create erro %d", rc);
        return -1;
    }
    pthread_detach(t);
    return 0;
}

int cab_rede_iniciar_ip(uint32_t ip)
{
    s_ip = ip;
    return cab_rede_iniciar("(pronto)");
}
