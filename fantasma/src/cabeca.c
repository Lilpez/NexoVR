/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * Ver cabeca.h. */
#include "cabeca.h"

#include <math.h>
#include <pthread.h>
#include <string.h>

#define PREVER_MAX_US 70000          /* alem disso a previsao erra mais do que ajuda */
/* O jogo pede a mao no instante em que acha que o quadro aparece (a grade do nosso headset falso), mas no
 * Quest a imagem aparece ~48 ms depois da pose (medido pela pagina) e esse pedido fica uns 30 ms
 * antes disso. Os controles vao adiantados esse tanto, como faz um headset de verdade: os sabres aparecem onde
 * a mao esta quando a imagem chega. So os controles: o giro da cabeca a pagina ja acerta no Quest. */
#define MAO_ADIANTE_US 45000   /* a regua honesta deu ~70 ms do Quest ao desenho; 30 deixava os sabres atrasados */
#define MAO_HW_EXTRA_US 35000   /* modo hardware: ~100 ms medidos contra ~48 no software, menos o que a fila cortou */
#define VIVA_US 500000
#define PAUSA_US 3000000             /* tirou o Quest e vestiu de novo */

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
#define ENTREGUES 32
static struct entregue { uint32_t seq; uint64_t pedida_us, idade_us; float quat[4]; } s_entregues[ENTREGUES];
static unsigned s_n_entregue;
static struct {
    cab_estado st;
    uint32_t seq, usada;
    uint64_t chegou;
    int64_t atraso_min;              /* menor (chegada - relogio do Quest): acerta os relogios */
    uint64_t atraso_desde;
    int64_t atraso_novo;
    uint64_t vale_em;                /* o instante da pose, no nosso relogio */
    float pos[3], q[4], lin[3], ang[3], olhos;
    /* o centro do jogo, no espaco do Quest: anda no chao e gira em pe; a altura e a do chao, ou a dos olhos se o jogo pedir */
    float centro[3], vira[4];        /* vira: do Quest para o jogo */
    uint32_t vezes;                  /* quantas vezes centrou */
    int pedido;
} s = {.vira = {0, 0, 0, 1}};
/* um controle; os relogios sao os da cabeca */
static struct {
    uint32_t seq, sessao;
    uint64_t chegou, vale_em;
    int ligado, rastreado, apertado;
    uint8_t botoes, toques, gatilho, stick[2];
    float pos[3], q[4], lin[3], ang[3];
} s_mao[2];

/* the bare hands' palms, in the Quest's space */
#define PALM_LIVE_US 150000
static struct {
    uint32_t seq, session;
    uint64_t seen[2];                /* 0 = never */
    float pos[2][3];
} s_palms;

/* A pose `us` microssegundos depois. */
static int64_t s_prever_max = PREVER_MAX_US;
static void prever(const float pos[3], const float q[4], const float lin[3], const float ang[3], int64_t us,
                   float o_pos[3], float o_q[4])
{
    const int64_t mx = s_prever_max;
    us = us > mx ? mx : us < -mx ? -mx : us;
    const float dt = (float)us / 1e6f;
    const float w = sqrtf(ang[0] * ang[0] + ang[1] * ang[1] + ang[2] * ang[2]);
    float dq[4] = {0, 0, 0, 1};
    if (w > 1e-5f) {
        const float k = sinf(w * dt * 0.5f) / w;
        dq[0] = ang[0] * k, dq[1] = ang[1] * k, dq[2] = ang[2] * k;
        dq[3] = cosf(w * dt * 0.5f);
    }
    fan_qmul(dq, q, o_q);
    for (int i = 0; i < 3; i++)
        o_pos[i] = pos[i] + lin[i] * dt;
}

/* So o pedido da pessoa: um jogo que centraliza ao receber o aviso ficaria em roda se o pedido dele avisasse tambem. */
static int s_avisar_centro;
int cab_avisar_centro(void) { return __atomic_exchange_n(&s_avisar_centro, 0, __ATOMIC_ACQ_REL); }

uint32_t cab_centre_count(void)
{
    pthread_mutex_lock(&s_lock);
    const uint32_t n = s.vezes;
    pthread_mutex_unlock(&s_lock);
    return n;
}

static void centrar(const float pos[3], const float q[4])
{
    const float frente[3] = {0, 0, -1};
    float f[3];
    fan_qrot(q, frente, f);
    const float n = sqrtf(f[0] * f[0] + f[2] * f[2]);
    if (n > 0.1f) {                  /* olhando para cima ou para baixo: fica o giro de antes */
        const float w = sqrtf((1 - f[2] / n) * 0.5f);  /* do cosseno do giro para o da metade */
        s.vira[0] = s.vira[2] = 0;
        s.vira[1] = w > 1e-3f ? f[0] / n / (2 * w) : 1;
        s.vira[3] = w > 1e-3f ? w : 0;
    }
    s.centro[0] = pos[0];
    s.centro[1] = fan_altura_olhos = pos[1];   /* so conta quando o jogo mede a altura a partir dos olhos */
    s.centro[2] = pos[2];
    s.vezes++;
    s.pedido = 0;
}

static void para_jogo(float pos[3], float q[4], float lin[3], float ang[3])
{
    const float p[3] = {pos[0] - s.centro[0], pos[1], pos[2] - s.centro[2]};
    float a[3], b[3], g[4];
    fan_qrot(s.vira, p, pos);
    if (fan_dos_olhos())
        pos[1] -= s.centro[1];
    if (fan_ao_vivo & 8)
        pos[0] = pos[2] = 0;
    fan_qmul(s.vira, q, g);
    memcpy(q, g, 16);
    fan_qrot(s.vira, lin, a);
    memcpy(lin, a, 12);
    fan_qrot(s.vira, ang, b);
    memcpy(ang, b, 12);
}

void cab_volta(float pos[3], float q[4])
{
    float p[3], g[4];
    pthread_mutex_lock(&s_lock);
    const float v[4] = {0, -s.vira[1], 0, s.vira[3]};
    fan_qrot(v, pos, p);
    fan_qmul(v, q, g);
    pos[0] = p[0] + s.centro[0];
    pos[1] = p[1] + (fan_dos_olhos() ? s.centro[1] : 0);
    pos[2] = p[2] + s.centro[2];
    pthread_mutex_unlock(&s_lock);
    memcpy(q, g, 16);
}


static cab_visao s_visao = {{1.11f, 1.19f, 1.24f, 1.34f}, 0.7f, 0};

void cab_ver_visao(cab_visao *o)
{
    pthread_mutex_lock(&s_lock);
    *o = s_visao;
    pthread_mutex_unlock(&s_lock);
}

int cab_por_visao(const uint8_t *b, size_t n)
{
    cab_visao v;
    if (n != CAB_BYTES || memcmp(b, "FANV", 4) != 0)
        return 0;
    memcpy(&v, b + 24, sizeof v);
    for (int i = 0; i < 4; i++)
        if (!(v.tan[i] >= 0.3f && v.tan[i] <= 4.0f))
            return 0;
    if (!(v.centro >= 0 && v.centro <= 2 && v.curva >= 0 && v.curva < 3))
        return 0;
    pthread_mutex_lock(&s_lock);
    s_visao = v;
    pthread_mutex_unlock(&s_lock);
    return 1;
}

static int finitos(const float *v, int n, float max)
{
    for (int i = 0; i < n; i++)
        if (!(v[i] >= -max && v[i] <= max))
            return 0;
    return 1;
}

int cab_pacote(const uint8_t *b, size_t n, uint64_t agora, uint8_t resp[16])
{
    uint32_t seq, sessao;
    uint16_t bits, centralizar;
    uint64_t relogio;
    float f[14];
    int ok = n == CAB_BYTES && !memcmp(b, "FAN1", 4);
    if (ok) {
        memcpy(&seq, b + 4, 4);
        memcpy(&sessao, b + 8, 4);
        memcpy(&bits, b + 12, 2);
        memcpy(&centralizar, b + 14, 2);
        memcpy(&relogio, b + 16, 8);
        memcpy(f, b + 24, sizeof f);
        ok = sessao && (bits & 1) && relogio < (1ull << 60) && finitos(f, 3, 100.0f) && finitos(f + 3, 4, 1.1f) &&
             finitos(f + 7, 3, 50.0f) && finitos(f + 10, 3, 100.0f) && f[13] >= 0.04f && f[13] <= 0.09f;
    }
    float norma = 0;
    if (ok) {
        norma = sqrtf(f[3] * f[3] + f[4] * f[4] + f[5] * f[5] + f[6] * f[6]);
        ok = norma > 0.9f && norma < 1.1f;
    }
    pthread_mutex_lock(&s_lock);
    /* Uma sessao nova so entra quando a atual ja se calou. */
    const int nova = ok && sessao != s.st.sessao;
    if (nova && s.st.sessao && agora - s.chegou < VIVA_US)
        ok = 0;
    if (ok && !nova && (int32_t)(seq - s.seq) <= 0)
        ok = 0;                      /* repetido ou fora de ordem */
    if (!ok) {
        s.st.recusados++;
        pthread_mutex_unlock(&s_lock);
        return 0;
    }
    const int64_t atraso = (int64_t)agora - (int64_t)relogio;
    if (nova) {
        s.st.sessao = sessao;
        s.st.recebidos = s.st.perdidos = 0;
        s.st.maior_vao_us = 0;
        s.atraso_min = s.atraso_novo = atraso;
        s.atraso_desde = agora;
    } else {
        s.st.perdidos += seq - s.seq - 1;
        if (agora - s.chegou > s.st.maior_vao_us)
            s.st.maior_vao_us = (uint32_t)(agora - s.chegou);
        /* o menor dos ultimos 5 a 10 s: a rede so atrasa, nunca adianta */
        if (atraso < s.atraso_novo)
            s.atraso_novo = atraso;
        if (agora - s.atraso_desde > 5000000) {
            s.atraso_min = s.atraso_novo;
            s.atraso_novo = atraso;
            s.atraso_desde = agora;
        }
        if (atraso < s.atraso_min)
            s.atraso_min = atraso;
    }
    const int centra = nova || s.pedido || centralizar != s.st.centralizar || agora - s.chegou > PAUSA_US;
    if (!nova && centralizar != s.st.centralizar)
        __atomic_store_n(&s_avisar_centro, 1, __ATOMIC_RELEASE);
    s.seq = seq;
    s.chegou = agora;
    s.vale_em = (uint64_t)((int64_t)relogio + s.atraso_min);
    memcpy(s.pos, f, 12);
    for (int i = 0; i < 4; i++)
        s.q[i] = f[3 + i] / norma;
    memcpy(s.lin, f + 7, 12);
    memcpy(s.ang, f + 10, 12);
    s.olhos = f[13];
    if (centra)
        centrar(s.pos, s.q);
    s.st.centralizar = centralizar;
    const uint32_t total = (uint32_t)++s.st.recebidos;
    pthread_mutex_unlock(&s_lock);
    memcpy(resp, "FANR", 4);
    memcpy(resp + 4, &seq, 4);
    memcpy(resp + 8, &sessao, 4);
    memcpy(resp + 12, &total, 4);
    return 1;
}

/* Mesmo instante, mesma resposta: o jogo pode pedir a pose do mesmo quadro mais de uma vez (para desenhar e para
 * anotar na camada). Se as respostas mudarem entre os pedidos, a imagem foi desenhada num giro e anotada noutro, e
 * a correcao do giro no Quest erra: ao virar a cabeca a imagem desloca e volta. */
#define FIXAS 64
static struct { uint64_t t, pedida; fan_pose p; } s_fixas[FIXAS];
static unsigned s_n_fixa;
static struct { uint64_t pedidos, repetidos, desde; float soma_graus, maior_graus; } s_giro;
static float graus_entre(const float a[4], const float b[4])
{
    float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    if (d < 0) d = -d;
    const float s2 = 1.0f - d * d;
    return s2 > 0 ? 2.0f * __builtin_sqrtf(s2) * 57.2958f : 0;   /* pequenos angulos: 2*sen(meio) */
}
/* Vale ja na proxima pose, como no headset de verdade: o jogo le a cabeca logo depois de pedir, e antes recebia a
 * posicao velha (o centro so mudava no pacote seguinte, e as respostas guardadas continuavam com o centro antigo). */
void cab_centrar(void)
{
    pthread_mutex_lock(&s_lock);
    if (s.st.sessao) {
        centrar(s.pos, s.q);
        memset(s_fixas, 0, sizeof s_fixas);
    } else
        s.pedido = 1;
    pthread_mutex_unlock(&s_lock);
}
static int cab_pose_nova(uint64_t t, fan_pose *o);
int cab_pose(uint64_t t, fan_pose *o)
{
    const uint64_t agora = fan_host_now_us();
    if (!cab_pose_nova(t, o))
        return 0;
    pthread_mutex_lock(&s_lock);
    static int olhos_antes;
    if (olhos_antes != fan_dos_olhos()) {   /* o jogo trocou de referencia: as respostas guardadas tem a altura velha */
        olhos_antes = !olhos_antes;
        memset(s_fixas, 0, sizeof s_fixas);
    }
    s_giro.pedidos++;
    int achou = -1;
    for (int i = 0; t && i < FIXAS; i++)
        if (s_fixas[i].t == t && agora - s_fixas[i].pedida < 100000)
            achou = i;
    if (achou >= 0) {
        const float g = graus_entre(s_fixas[achou].p.quat, o->quat);
        s_giro.repetidos++;
        s_giro.soma_graus += g;
        if (g > s_giro.maior_graus) s_giro.maior_graus = g;
        *o = s_fixas[achou].p;       /* a mesma de antes */
    } else if (t) {
        const unsigned i = s_n_fixa++ % FIXAS;
        s_fixas[i].t = t;
        s_fixas[i].pedida = agora;
        s_fixas[i].p = *o;
        struct entregue *r = &s_entregues[s_n_entregue++ % ENTREGUES];   /* para a regua do atraso */
        r->seq = s.seq;
        r->pedida_us = agora;
        r->idade_us = agora - s.chegou;
        memcpy(r->quat, o->quat, 16);
    }
    if (!s_giro.desde)
        s_giro.desde = agora;
    if (agora - s_giro.desde >= 10000000) {
        const double seg = (agora - s_giro.desde) / 1e6;
        fan_host_log("giro: o jogo pediu a pose %.1f vezes/s, %.1f repetindo o instante; a resposta mudaria %.2f graus em media (maior %.2f) -> agora fica igual",
                     s_giro.pedidos / seg, s_giro.repetidos / seg,
                     s_giro.repetidos ? s_giro.soma_graus / s_giro.repetidos : 0.0, s_giro.maior_graus);
        memset(&s_giro, 0, sizeof s_giro);
        s_giro.desde = agora;
    }
    pthread_mutex_unlock(&s_lock);
    return 1;
}
static int cab_pose_nova(uint64_t t, fan_pose *o)
{
    const uint64_t agora = fan_host_now_us();
    if (!t)
        t = agora;
    pthread_mutex_lock(&s_lock);
    if (!s.st.sessao) {
        pthread_mutex_unlock(&s_lock);
        return 0;
    }
    /* Sem noticias ha meio segundo: fica onde estava, parada. */
    const int viva = agora < s.chegou + VIVA_US;
    memset(o, 0, sizeof *o);
    prever(s.pos, s.q, s.lin, s.ang, viva ? (int64_t)(t - s.vale_em) : 0, o->pos, o->quat);
    for (int i = 0; i < 3; i++) {
        o->lin_vel[i] = viva ? s.lin[i] : 0;
        o->ang_vel[i] = viva ? s.ang[i] : 0;
    }
    para_jogo(o->pos, o->quat, o->lin_vel, o->ang_vel);
    o->centro = s.vezes;
    const float olhos = s.olhos;
    s.usada = s.seq;
    pthread_mutex_unlock(&s_lock);
    fan_olhos(o, olhos, 0);          /* as lentes do Quest 2 olham reto */
    return 1;
}

int cab_controle(const uint8_t *b, size_t n, uint64_t agora)
{
    uint32_t seq, sessao;
    uint16_t bits;
    uint64_t relogio;
    float f[13];
    if (n != CAB_BYTES || memcmp(b, "FANC", 4) != 0)
        return 0;
    memcpy(&seq, b + 4, 4);
    memcpy(&sessao, b + 8, 4);
    memcpy(&bits, b + 12, 2);
    memcpy(&relogio, b + 16, 8);
    memcpy(f, b + 24, sizeof f);
    const int lado = (bits & 4) != 0;
    int rastreado = (bits & 3) == 3;
    float norma = 1;
    if (rastreado) {
        if (!finitos(f, 3, 100.0f) || !finitos(f + 3, 4, 1.1f) || relogio >= (1ull << 60))
            return 0;
        norma = sqrtf(f[3] * f[3] + f[4] * f[4] + f[5] * f[5] + f[6] * f[6]);
        if (!(norma > 0.9f && norma < 1.1f))
            return 0;
        if (!finitos(f + 7, 3, 50.0f) || !finitos(f + 10, 3, 100.0f))
            memset(f + 7, 0, 24);    /* um salto do rastreio: sem prever */
    }
    pthread_mutex_lock(&s_lock);
    const int nova = s_mao[lado].sessao != sessao;
    if (!sessao || sessao != s.st.sessao || (!nova && (int32_t)(seq - s_mao[lado].seq) <= 0)) {
        pthread_mutex_unlock(&s_lock);
        return 0;
    }
    if (nova)
        s_mao[lado].apertado = 0;
    s_mao[lado].sessao = sessao;
    s_mao[lado].seq = seq;
    s_mao[lado].chegou = agora;
    s_mao[lado].ligado = (bits & 2) != 0;
    s_mao[lado].rastreado = rastreado;
    s_mao[lado].botoes = b[14];
    s_mao[lado].toques = b[15];
    s_mao[lado].gatilho = b[76];
    /* o aperto do Quest e gradual e o L1 do Sense nao: liga firme, solta folgado */
    s_mao[lado].apertado = b[77] > (s_mao[lado].apertado ? 89 : 140);
    s_mao[lado].stick[0] = b[78];
    s_mao[lado].stick[1] = b[79];
    if (rastreado) {
        s_mao[lado].vale_em = (uint64_t)((int64_t)relogio + s.atraso_min);
        memcpy(s_mao[lado].pos, f, 12);
        for (int i = 0; i < 4; i++)
            s_mao[lado].q[i] = f[3 + i] / norma;
        memcpy(s_mao[lado].lin, f + 7, 12);
        memcpy(s_mao[lado].ang, f + 10, 12);
    }
    pthread_mutex_unlock(&s_lock);
    return 1;
}

int cab_palms(const uint8_t *b, size_t n, uint64_t agora)
{
    uint32_t seq, session;
    uint16_t bits;
    float f[6];
    if (n != CAB_BYTES || memcmp(b, "FANP", 4) != 0)
        return 0;
    memcpy(&seq, b + 4, 4);
    memcpy(&session, b + 8, 4);
    memcpy(&bits, b + 12, 2);
    memcpy(f, b + 24, sizeof f);
    for (int i = 0; i < 2; i++)
        if ((bits >> i & 1) && !finitos(f + 3 * i, 3, 100.0f))
            return 0;
    pthread_mutex_lock(&s_lock);
    const int fresh = s_palms.session != session;
    if (!session || session != s.st.sessao || (!fresh && (int32_t)(seq - s_palms.seq) <= 0)) {
        pthread_mutex_unlock(&s_lock);
        return 0;
    }
    if (fresh)
        s_palms.seen[0] = s_palms.seen[1] = 0;
    s_palms.session = session;
    s_palms.seq = seq;
    for (int i = 0; i < 2; i++)
        if (bits >> i & 1) {
            memcpy(s_palms.pos[i], f + 3 * i, 12);
            s_palms.seen[i] = agora;
        }
    pthread_mutex_unlock(&s_lock);
    return 1;
}

int cab_palm_at(int side, float pos[3])
{
    const uint64_t agora = fan_host_now_us();
    float q[4] = {0, 0, 0, 1}, lin[3] = {0}, ang[3] = {0};
    side &= 1;
    pthread_mutex_lock(&s_lock);
    const int ok = s_palms.seen[side] && s_palms.session == s.st.sessao && agora < s_palms.seen[side] + PALM_LIVE_US;
    if (ok) {
        memcpy(pos, s_palms.pos[side], 12);
        para_jogo(pos, q, lin, ang);
    }
    pthread_mutex_unlock(&s_lock);
    return ok;
}

/* do lado do Quest para os bits do scePad: [lado][bit] */
static uint32_t bits_pad(int lado, uint8_t b)
{
    static const uint32_t k[2][6] = {
        {FAN_BT_L2, FAN_BT_L1, FAN_BT_QUADRADO, FAN_BT_TRIANGULO, FAN_BT_L3, FAN_BT_CREATE},
        {FAN_BT_R2, FAN_BT_R1, FAN_BT_XIS, FAN_BT_CIRCULO, FAN_BT_R3, FAN_BT_OPTIONS},
    };
    uint32_t o = 0;
    for (int i = 0; i < 6; i++)
        if (b >> i & 1)
            o |= k[lado][i];
    return o;
}

int cab_controle_at(int lado, uint64_t t, fan_controle *o)
{
    const uint64_t agora = fan_host_now_us();
    if (!t)
        t = agora;
    lado &= 1;
    memset(o, 0, sizeof *o);
    o->stick[0] = o->stick[1] = 128;
    o->quat[3] = 1;
    pthread_mutex_lock(&s_lock);
    /* sem noticias ha meio segundo: desligado, e nenhum botao fica preso */
    o->conectado = s_mao[lado].ligado && s_mao[lado].sessao == s.st.sessao && agora < s_mao[lado].chegou + VIVA_US;
    if (o->conectado) {
        const uint8_t gat = s_mao[lado].gatilho;
        /* gatilho e aperto saem dos valores, como no Sense: o L2 liga num toque leve */
        o->botoes = bits_pad(lado, (uint8_t)((s_mao[lado].botoes & 0x3c) | (gat > 25) | s_mao[lado].apertado << 1));
        o->toques = bits_pad(lado, s_mao[lado].toques & 0x1f);
        o->gatilho = gat;
        memcpy(o->stick, s_mao[lado].stick, 2);
        o->rastreado = s_mao[lado].rastreado;
    }
    if (o->rastreado) {
        float mira[4];
        /* Modo hardware (a imagem vem pela captura do PS5): chega ~35 ms mais tarde, entao os controles vao mais a frente */
        extern int g_cod_hw __attribute__((weak));   /* espelho.c; fraco para os testes que nao o tem */
        const int hw = &g_cod_hw ? __atomic_load_n(&g_cod_hw, __ATOMIC_RELAXED) : 0;
        const int64_t adiante = (int64_t)(t - s_mao[lado].vale_em) + MAO_ADIANTE_US + (hw ? MAO_HW_EXTRA_US : 0);
        s_prever_max = hw ? PREVER_MAX_US + MAO_HW_EXTRA_US : PREVER_MAX_US;
        prever(s_mao[lado].pos, s_mao[lado].q, s_mao[lado].lin, s_mao[lado].ang, adiante, o->pos, mira);
        s_prever_max = PREVER_MAX_US;
        static int64_t soma, n;
        static uint64_t antes;
        soma += adiante, n++;
        if (agora - antes > 10000000 && n) {
            fan_host_log("controles: adiantados %.1f ms em media (pedido do jogo + %d ms)", (double)soma / n / 1000.0, (MAO_ADIANTE_US + (hw ? MAO_HW_EXTRA_US : 0)) / 1000);
            antes = agora, soma = n = 0;
        }
        const float a = -FAN_SENSE_GRAUS * 3.14159265f / 360.0f;
        const float baixo[4] = {sinf(a), 0, 0, cosf(a)};
        fan_qmul(mira, baixo, o->quat);
        memcpy(o->lin_vel, s_mao[lado].lin, 12);
        memcpy(o->ang_vel, s_mao[lado].ang, 12);
        para_jogo(o->pos, o->quat, o->lin_vel, o->ang_vel);
    }
    pthread_mutex_unlock(&s_lock);
    return 1;
}

/* Diagnostico: a pose que o jogo anotou na camada e a mesma que demos para o instante do quadro? Se nao for, o
 * jogo desenhou com outra (ou anota outra), e a correcao do giro no Quest erra (imagem dupla, fora do lugar). */
void cab_conferir_camada(uint64_t previsto, const float qj[4], const float pj[3])
{
    static uint64_t desde, n, sem;
    static double soma_g, soma_cm;
    static float maior_g, maior_cm;
    const uint64_t agora = fan_host_now_us();
    pthread_mutex_lock(&s_lock);
    int achou = -1;
    for (int i = 0; previsto && i < FIXAS; i++)
        if (s_fixas[i].t == previsto) achou = i;
    if (achou >= 0) {
        const float g = graus_entre(s_fixas[achou].p.quat, qj);
        float d2 = 0;
        for (int k = 0; k < 3; k++) { const float d = s_fixas[achou].p.pos[k] - pj[k]; d2 += d * d; }
        const float cm = __builtin_sqrtf(d2) * 100.0f;
        soma_g += g; soma_cm += cm; n++;
        if (g > maior_g) maior_g = g;
        if (cm > maior_cm) maior_cm = cm;
    } else
        sem++;
    pthread_mutex_unlock(&s_lock);
    if (!desde) desde = agora;
    if (agora - desde >= 10000000) {
        fan_host_log("camada: pose anotada pelo jogo x pose que demos ao quadro: giro %.2f graus (maior %.2f), posicao %.1f cm (maior %.1f); %llu quadros, %llu sem a pose dada",
                     n ? soma_g / n : 0.0, maior_g, n ? soma_cm / n : 0.0, maior_cm, (unsigned long long)n, (unsigned long long)sem);
        soma_g = soma_cm = 0; maior_g = maior_cm = 0; n = sem = 0; desde = agora;
    }
}

uint32_t cab_seq_do_quadro(const float qj[4])
{
    static uint64_t soma_pose, soma_saida, n, sem_par, desde;
    const uint64_t agora = fan_host_now_us();
    pthread_mutex_lock(&s_lock);
    int melhor = -1;
    float maior = 0.99999f;
    for (int i = 0; i < ENTREGUES; i++) {
        const struct entregue *r = &s_entregues[i];
        float d = r->quat[0] * qj[0] + r->quat[1] * qj[1] + r->quat[2] * qj[2] + r->quat[3] * qj[3];
        if (d < 0) d = -d;
        if (r->pedida_us && d > maior) {
            maior = d;
            melhor = i;
        }
    }
    uint32_t seq = s.usada;
    if (melhor >= 0) {
        seq = s_entregues[melhor].seq;
        soma_pose += s_entregues[melhor].idade_us;
        soma_saida += agora - s_entregues[melhor].pedida_us;
        n++;
    } else
        sem_par++;
    pthread_mutex_unlock(&s_lock);
    if (!desde)
        desde = agora;
    if (agora - desde >= 10000000) {
        if (n)
            fan_host_log("regua: pose ja tinha %.1f ms quando o jogo pediu; do pedido do jogo ate o quadro sair %.1f ms; %llu quadros sem par",
                         soma_pose / 1000.0 / n, soma_saida / 1000.0 / n, (unsigned long long)sem_par);
        else
            fan_host_log("regua: nenhum quadro casou com uma pose entregue (%llu)", (unsigned long long)sem_par);
        soma_pose = soma_saida = n = sem_par = 0;
        desde = agora;
    }
    return seq;
}

uint32_t cab_seq(void)
{
    pthread_mutex_lock(&s_lock);
    const uint32_t n = s.usada;
    pthread_mutex_unlock(&s_lock);
    return n;
}

void cab_ler(cab_estado *o)
{
    pthread_mutex_lock(&s_lock);
    s.st.viva = s.st.sessao && fan_host_now_us() < s.chegou + VIVA_US;
    *o = s.st;
    s.st.maior_vao_us = 0;
    pthread_mutex_unlock(&s_lock);
}
