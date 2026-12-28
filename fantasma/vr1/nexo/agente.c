/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR) and the authors credited below and in CREDITS.md. Additional terms: see NOTICE.md
 * O lado do agente: aponta as funcoes do PS VR2 para o NexoVR e entrega cada quadro montado ao Quest.
 * Toma o lugar de gen1.c do Ghost VR, que falava com a placa pela biblioteca do PS VR2. */
#include "nexo.h"
#include "hooks_decl.h"
#include "medidas.h"
#include "janela.h"
#include "gpu_yuv.h"
#include "../../src/cabeca.h"

int fan_scePadVrControllerSetTriggerEffects_nada(s32 a, s32 b, const void *c) { (void)a; (void)b; (void)c; return 0; }
void nx_comecar(u32 ip);
void nx_ip(u32 ip);
void nx_mandar(const fan_quadro *q, const u8 *yuv, unsigned w, unsigned h);
int nx_chip_ligar(void *memoria);
void nx_chip_cabe(int nivel);
int chip_tamanho(unsigned *w, unsigned *h);
#define NX_RESTO (128ul << 20)           /* 4 imagens de 3840x2160, os olhos montados e a TV */
#define NX_CHIP_MEMORIA (96ul << 20)     /* CHIP_MEMORIA de chip.h: 3840x2160 pediu 88 MB no PS5 */

/* -- o que ponte.c pede ------------------------------------------------------ */
void nx_diga(const char *l) { LOG("nexo: %s", l); }
u64 nx_agora(void) { return sceKernelGetProcessTime(); }
int nx_dormir(u32 us) { return sceKernelUsleep(us); }
int nx_linha(void *(*f)(void *), void *x)
{
    u8 attr[64], thr[16];
    scePthreadAttrInit(attr);
    scePthreadAttrSetstacksize(attr, 256 * 1024);
    const int rc = scePthreadCreate(thr, attr, f, x, "NexoVR");
    scePthreadAttrDestroy(attr);
    return rc;
}
/* So memoria do tipo 0 (WB_ONION): o processador le a imagem inteira a cada quadro. Da reserva do Ghost VR, que ele tira
 * antes de o jogo medir a memoria; sem ela, do que sobrar no jogo. */
void *nexo_memoria(size_t n)
{
    n = (n + 0xffff) & ~(size_t)0xffff;
    if (vr2_has_reserve() && vr2_room() >= n + 0x10000)
        return vr2_dalloc(n, 0x10000);
    return vr2_dalloc_type(n, 0x10000, 0);
}

/* -- o PS VR2 que nao existe -------------------------------------------------- */
static int quest_presente(u64 folga_us)      /* o Quest falou ha pouco */
{
    static volatile u64 ultima;
    cab_estado e;
    cab_ler(&e);
    const u64 agora = now_us();
    if (e.viva)
        ultima = agora;
    return ultima && agora - ultima < folga_us;
}
static int nx_ficha(void *info)
{
    const int rc = fan_sceHmd2GetDeviceInformation(info);
    static volatile u32 veio;
    if (rc)
        return rc;
    const int aqui = quest_presente(5000000);
    if (aqui)
        veio = 1;
    if (!veio)
        *(u32 *)info = 2;            /* ainda desligado: o jogo espera sem ir ao headset */
    ((u8 *)info)[20] = (u8)aqui;     /* cinco segundos sem o Quest = fora da cabeca (o jogo pausa) */
    return 0;
}
static int nx_onde(const void *p, void *r)
{
    cab_estado e;
    cab_ler(&e);
    return e.sessao ? fan_sceVrTracker2GetResult(p, r) : -1;   /* sem Quest nao ha cabeca: nada de pose inventada */
}
static int (*s_pad)(s32, s32, s32, const void *);
static int nx_pad(s32 user, s32 tipo, s32 i, const void *p)
{
    return tipo == 3 || tipo == 4 ? fan_scePadOpen(user, tipo, i, p) : s_pad ? s_pad(user, tipo, i, p) : -1;
}

/* a 120 o Quest recebe um quadro sim, um nao (nexo_vez): o ritmo e sempre 60 */
static int nx_ritmo(u64 meia, u64 a, u64 b) { return fan_sceHmd2ReprojectionSetRenderConfig(meia | (g_vr.refresh_hz == 120), a, b); }

void nexo_iniciar(void)
{
    s_pad = scePadOpen;
    scePadOpen = nx_pad;
    scePadVrControllerReadState = fan_scePadVrControllerReadState;
    scePadVrControllerSetVibrationMode = fan_scePadVrControllerSetVibrationMode;
    scePadVrControllerSetVibration = fan_scePadVrControllerSetVibration;
    scePadVrControllerSetTriggerEffects = fan_scePadVrControllerSetTriggerEffects_nada;
    sceHmd2Initialize = fan_sceHmd2Initialize;
    sceHmd2Open = fan_sceHmd2Open;
    sceHmd2GetDeviceInformation = nx_ficha;
    sceHmd2GetFieldOfViewWithoutHandle = fan_sceHmd2GetFieldOfViewWithoutHandle;
    sceHmd2ReprojectionEnableVrMode = fan_sceHmd2ReprojectionEnableVrMode;
    sceHmd2ReprojectionDisableVrMode = fan_sceHmd2ReprojectionDisableVrMode;
    sceHmd2ReprojectionSetRenderConfig = nx_ritmo;
    sceVrTracker2QueryMemory = fan_sceVrTracker2QueryMemory;
    sceVrTracker2Initialize = fan_sceVrTracker2Initialize;
    sceVrTracker2RegisterDevice = fan_sceVrTracker2RegisterDevice;
    sceVrTracker2GetResult = nx_onde;
    LOG("nexo: o NexoVR responde no lugar do PS VR2 (Quest %u.%u.%u.%u)", tgovr_hdr.quest_ip & 255, tgovr_hdr.quest_ip >> 8 & 255,
        tgovr_hdr.quest_ip >> 16 & 255, tgovr_hdr.quest_ip >> 24);
    nx_comecar(tgovr_hdr.quest_ip);
}
void nexo_visao(float tan[4], float *centro)
{
    cab_visao v;
    cab_ver_visao(&v);
    memcpy(tan, v.tan, sizeof v.tan);
    *centro = v.centro;
}
int nexo_palm(int hand, float pos[3])
{
    static volatile u32 said;
    if (!cab_palm_at(hand, pos))
        return 0;
    if (!__atomic_exchange_n(&said, 1, __ATOMIC_RELAXED))
        LOG("nexo: the Quest sees the player's hands");
    return 1;
}
u32 nexo_centre_count(void) { return cab_centre_count(); }
void nexo_recentrar(void)
{
    if (cab_avisar_centro())
        vr_request_recenter("no Quest");
}

/* -- a nossa fila de contas na placa ------------------------------------------ */
#define FILA_DW 16384u
static struct {
    u32 *fila;
    volatile u32 *lido;
    u32 wp;
    s32 vqid;
    volatile u32 pronta, trava;
    int (*sino)(u32, u32);
} g;

/* -- o chip de video (modulo/chip.c) --------------------------------------------- */
#define CHIP_LIB 5                   /* a lista do injetor (main.c, g_libs): libSceResourceArbitrator, libSceVenc */
static int s_chip;
static void abrir_chip(void)
{
#ifndef NEXO_CHIP                    /* CHIP_VR1=1 ao construir: o chip em jogo de PS4 ainda nao foi provado no PS5 */
    LOG("nexo: chip de video: desligado nesta versao; compressao por programa");
    return;
#endif
    static const char *const nomes[2] = {"/tgovr/libSceResourceArbitrator.sprx", "/tgovr/libSceVenc.sprx"};
    static int foi;
    int h[2] = {-1, -1};
    if (foi)
        return;
    foi = 1;
    /* da reserva feita antes de o jogo comecar, a mesma da imagem. Pedir na hora o que sobra acima do jogo, em tipo 12, foi
     * recusado no PS5 (Ninja Legends, com 320 MB livres). */
    const size_t tem = vr2_has_reserve() ? vr2_room() : 0;
    void *m = tem >= NX_CHIP_MEMORIA + NX_RESTO ? vr2_dalloc(NX_CHIP_MEMORIA, 0x10000) : 0;
    LOG("nexo: chip de video: reserva com %lu MB livres, memoria dele %s", (u64)tem >> 20, m ? "separada" : "nao cabe; compressao por programa");
    if (!m)
        return;
    for (int i = 0; i < 2; i++) {
        int r = 0;
        agent_call(CMD_STAGE, (u64)(CHIP_LIB + i), 0, 0, 0, 3000, 4, 0);
        h[i] = sceKernelLoadStartModule(nomes[i], 0, 0, 0, 0, &r);
        LOG("nexo: chip de video: %s -> 0x%x (0x%x)", nomes[i], h[i], r);
        if (h[i] < 0)
            break;
    }
    /* o que faltou ligar nelas cai no nosso aviso; o injetor tambem desfaz a pasta */
    agent_call(CMD_STUB, h[0] >= 0 ? (u64)h[0] : 0, h[1] >= 0 ? (u64)h[1] : 0, 0, 0, 3000, 4, 0);
    if (h[1] >= 0) {
        agent_request(CMD_RESOLVE);
        s_chip = nx_chip_ligar(m) == 0;
    }
    LOG("nexo: chip de video: %s", s_chip ? "pronto para abrir" : "fora; compressao por programa");
}

int nexo_fila(void)
{
    if (g.pronta)
        return 0;
    abrir_chip();
    int (*mapa)(u32, u32, void *, u32, void *) = 0;
    /* a que o proprio jogo usa, se ele usa; senao a da biblioteca, no modo comum ou no do PS4 Pro */
    if (orig_sceGnmMapComputeQueue && orig_sceGnmDingDong)
        mapa = (int (*)(u32, u32, void *, u32, void *))orig_sceGnmMapComputeQueue, g.sino = (int (*)(u32, u32))orig_sceGnmDingDong;
    else if (p_MapComputeQueue && p_DingDong)
        mapa = p_MapComputeQueue, g.sino = p_DingDong;
    else if (p_MapComputeQueueNeo && p_DingDongNeo)
        mapa = p_MapComputeQueueNeo, g.sino = p_DingDongNeo;
    if (!mapa) {
        LOG("nexo: sem como abrir uma fila de contas na placa");
        return -1;
    }
    u8 *m = vr2_dalloc(FILA_DW * 4 + 0x10000, 0x10000);
    if (!m)
        return -1;
    g.fila = (u32 *)m;
    g.lido = (volatile u32 *)(m + FILA_DW * 4);
    /* as que system.c guardava para o PS VR2 (cq_psvr2): nenhum jogo fica com elas */
    static const u8 k[3][2] = {{1, 0}, {2, 0}, {2, 1}};
    for (int i = 0; i < 3; i++) {
        g.vqid = mapa(k[i][0], k[i][1], m, FILA_DW, (void *)g.lido);
        LOG("nexo: fila de contas %u/%u -> 0x%x", k[i][0], k[i][1], g.vqid);
        if (g.vqid > 0) {
            __atomic_store_n(&g.pronta, 1, __ATOMIC_RELEASE);
            return 0;
        }
    }
    return -1;
}
int gen1_queue_ready(void) { return (int)__atomic_load_n(&g.pronta, __ATOMIC_ACQUIRE); }
int gen1_submit_acb(const u32 *cb, u32 n)
{
    if (!gen1_queue_ready() || !n || n >= FILA_DW / 2)
        return -1;
    while (__atomic_exchange_n(&g.trava, 1, __ATOMIC_ACQUIRE))    /* a TV manda da linha dela */
        sceKernelUsleep(20);
    int rc = -1;
    for (u32 i = 0; i < 20000; i++) {
        if ((*g.lido % FILA_DW + FILA_DW - g.wp - 1) % FILA_DW >= n) {
            g.wp = jan_fila(g.fila, FILA_DW, g.wp, cb, n);
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
            rc = g.sino((u32)g.vqid, g.wp);
            break;
        }
        sceKernelUsleep(50);
    }
    __atomic_store_n(&g.trava, 0, __ATOMIC_RELEASE);
    static u32 ditos;
    if (rc)
        LOG_FIRST(ditos, 8, "nexo: a fila recusou %u palavras (0x%x; lido %u, escrito %u)", n, rc, *g.lido, g.wp);
    return rc;
}

/* -- o relogio do headset: nao ha painel da Sony, entao e a hora ---------------- */
static volatile u64 s_desde;
static volatile u32 s_mostrados;
static u64 periodo_ns(void) { return 1001000000ull / (g_vr.refresh_hz == 90 ? 90 : 120); }
u32 gen1_refreshes(void) { const u64 d = s_desde; return d ? (u32)((now_us() - d) * 1000 / periodo_ns()) + 1 : 0; }
u64 gen1_refresh_us(void) { const u64 d = s_desde; return d ? d + (u64)(gen1_refreshes() - 1) * periodo_ns() / 1000 : 0; }
void gen1_flip_counts(u32 *r, u32 *s, u32 *a)
{
    *r = gen1_refreshes(), *s = s_mostrados;
    *a = *r > *s ? *r - *s : 0;
}
struct gen1_take gen1_taken(void) { return (struct gen1_take){0, 0, gen1_refreshes(), gen1_refresh_us()}; }
/* do caminho antigo, sem uso aqui */
void gen1_install(const int h[NLIBS]) { (void)h; }
int gen1_upload_shader(void) { return 0; }
void gen1_note_game_tsharp(const u32 *t) { (void)t; }
void gen1_label(u64 *tem, u64 *quer) { *tem = *quer = 0; }
void gen1_log_last(const char *por) { LOG("nexo: %s; fila lida ate %u, escrita ate %u", por, g.lido ? *g.lido : 0, g.wp); }
volatile u32 g_display_pitch;

/* -- os olhos montados -> a imagem do Quest ------------------------------------- */
#define NSAIDA 4                     /* uma sendo escrita, duas na espera do codificador, uma sendo comprimida */
#define TAM_SAIDA ((size_t)NX_LARG * NX_ALT * 3 / 2)
struct yk { u32 olho[2][8], saida[4], casas, larg, alt, faixa; };
_Static_assert(__builtin_offsetof(struct yk, casas) == 80 && sizeof(struct yk) == 96, "gpu_yuv.c, struct yk");
static struct {
    u8 *m;                           /* programa, +0x4000 numeros, +0x5000 comandos, +0x6000 aviso */
    u8 *saida[NSAIDA];
    size_t tam;
    u32 seq, vez;
    int parou;
} y;

static u32 pm4(u32 op, u32 n) { return 0xc0000000u | ((n - 1) << 16) | (op << 8); }
/* como build() de compose.c, com um despacho so */
static u32 comandos(u32 *c, u64 prog, u64 k, u64 aviso, u32 seq, u32 larg, u32 alt)
{
    u32 n = 0;
    c[n++] = pm4(0x58, 6), c[n++] = (1u << 22) | (1u << 23) | (1u << 27) | (1u << 29);
    c[n++] = 0xffffffffu, c[n++] = 0xff, c[n++] = 0, c[n++] = 0, c[n++] = 0x0a;
    c[n++] = pm4(0x76, 4), c[n++] = 0x204, c[n++] = 0, c[n++] = 0, c[n++] = 0;
    c[n++] = pm4(0x76, 4), c[n++] = 0x207, c[n++] = 8, c[n++] = 8, c[n++] = 1;
    c[n++] = pm4(0x76, 3), c[n++] = 0x20c, c[n++] = (u32)(prog >> 8), c[n++] = (u32)(prog >> 40);
    c[n++] = pm4(0x76, 3), c[n++] = 0x212;
    c[n++] = ((K_YUV_VGPRS - 1) / 4) | (((K_YUV_SGPRS - 1) / 8) << 6) | (0xc0u << 12) | (1u << 21);
    c[n++] = (2u << 1) | (1u << 7) | (1u << 8) | (1u << 11);
    c[n++] = pm4(0x76, 3), c[n++] = 0x240, c[n++] = (u32)k, c[n++] = (u32)(k >> 32);
    c[n++] = pm4(0x15, 4), c[n++] = (larg + 7) / 8, c[n++] = (alt + 7) / 8, c[n++] = 1, c[n++] = 0x41;
    c[n++] = pm4(0x49, 6), c[n++] = (1u << 16) | (1u << 17) | (1u << 15) | (5u << 8) | 0x14, c[n++] = 1u << 29;
    c[n++] = (u32)aviso, c[n++] = (u32)(aviso >> 32), c[n++] = seq, c[n++] = 0;
    return n;
}
static int montar(void)
{
    static u64 tentou;
    if (y.saida[NSAIDA - 1])
        return 0;
    if (tentou && now_us() - tentou < 1000000)
        return -1;
    tentou = now_us();
    if (!y.m) {
        if (!(y.m = vr2_dalloc(0x10000, 0x10000)))
            return -1;
        _Static_assert(sizeof k_yuv <= 0x4000, "o programa cabe");
        memcpy(y.m, k_yuv, sizeof k_yuv);
    }
    if (!y.tam) {                    /* com o chip, a imagem pode ser de 3840x2160 */
        const int grande = s_chip && (!vr2_has_reserve() || vr2_room() >= NSAIDA * (NX_MAX + 0x10000) + 0x100000);
        y.tam = grande ? NX_MAX : TAM_SAIDA;
        nx_chip_cabe(grande ? 2 : 0);
    }
    for (int i = 0; i < NSAIDA; i++)
        if (!y.saida[i] && !(y.saida[i] = nexo_memoria(y.tam))) {
            LOG("nexo: sem memoria para a imagem do Quest (%d de %d)", i, NSAIDA);
            return -1;
        }
    LOG("nexo: imagem do Quest %ux%u, %d na roda, %lu KB cada", NX_LARG, NX_ALT, NSAIDA, (u64)y.tam >> 10);
    return 0;
}

/* jogo de 120 quadros: o Quest e o codificador recebem um sim, um nao */
int nexo_vez(void)
{
    static u32 pula;
    return !(g_vr.refresh_hz == 120 && !vr2_half_rate() && (pula++ & 1));
}
int nexo_enviar(const struct compose_target *t, const struct eye_window w[2], const float pos[3], const float rot[4])
{
    static u64 quadro;
    if (y.parou || montar() != 0)
        return -1;
    nx_ip(tgovr_hdr.quest_ip);
    if (!s_desde)
        s_desde = now_us();
    unsigned larg = NX_LARG, alt = NX_ALT;       /* o chip aberto diz o tamanho dele */
    if (chip_tamanho(&larg, &alt) && (size_t)larg * alt * 3 / 2 > y.tam)
        return -1;
    u8 *saida = y.saida[y.vez];
    y.vez = (y.vez + 1) % NSAIDA;
    quadro++;
    struct yk *k = (struct yk *)(y.m + 0x4000);
    memset(k, 0, sizeof *k);
    memcpy(k->olho, t->tsharp, sizeof k->olho);
    k->saida[0] = (u32)(u64)saida, k->saida[1] = (u32)((u64)saida >> 32) & 0xffff;
    k->saida[2] = (u32)y.tam;
    k->larg = larg, k->alt = alt, k->faixa = NX_FAIXA_DE(alt);
    k->saida[3] = 4u | 5u << 3 | 6u << 6 | 7u << 9 | 4u << 12 | 4u << 15;   /* xyzw, UINT, 32 bits */
    k->casas = jan_casas((unsigned)(quadro & 255));
    volatile u32 *aviso = (volatile u32 *)(y.m + 0x6000);
    const u32 seq = ++y.seq, n = comandos((u32 *)(y.m + 0x5000), (u64)y.m, (u64)k, (u64)aviso, seq, larg, alt);
    __asm__ volatile("mfence" ::: "memory");
    const u64 t0 = now_us();
    if (gen1_submit_acb((u32 *)(y.m + 0x5000), n) != 0)
        return -1;
    for (int i = 0; *aviso != seq; i++) {
        if (i > 20000) {             /* mais de 1 s: a placa nao volta */
            y.parou = 1;
            gen1_log_last("a imagem do Quest nao ficou pronta: parei");
            return -1;
        }
        vr2_nap(50);
    }
    static u64 soma, pior, vezes, desde;
    const u64 d = now_us() - t0;
    soma += d, vezes++, pior = d > pior ? d : pior;
    fan_quadro q;
    memset(&q, 0, sizeof q);
    q.quadro = quadro;
    for (int e = 0; e < 2; e++)
        q.tan[e][0] = w[e].left, q.tan[e][1] = w[e].right, q.tan[e][2] = w[e].up, q.tan[e][3] = w[e].down;
    memcpy(q.pos, pos, 12);
    memcpy(q.quat, rot, 16);
    float tan[4], centro;
    nexo_visao(tan, &centro);
    q.formato = (u8)(1 + (int)(centro * 100 + 0.5f));
    nx_mandar(&q, saida, larg, alt);
    s_mostrados++;
    if (!desde)
        desde = t0;
    if (t0 - desde >= 10000000) {
        LOG("nexo: %lu quadros ao Quest em 10 s, %lu us na placa cada (pior %lu)", vezes, soma / vezes, pior);
        soma = pior = vezes = 0, desde = t0;
    }
    return 0;
}
