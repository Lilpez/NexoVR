/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * Sem argumento: uma cabeca simulada, rede com tremida e perdas. Com "rede <arquivo com o IP>":
 * liga de verdade para a ponte por 12 s, para testar a ponte. */
#include "../src/cabeca.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static uint64_t now; static int real, fails;
uint64_t fan_host_now_us(void)
{
    if (!real) return now;
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000 + (uint64_t)t.tv_nsec / 1000;
}
void fan_host_log(const char *f, ...) { va_list a; va_start(a, f); if (real) { vprintf(f, a); puts(""); } va_end(a); }
#define CHECK(c) do { if (!(c)) { fails++; if (fails < 20) printf("FALHOU linha %d: %s\n", __LINE__, #c); } } while (0)

static void verdade(double t, float *yaw, float *yv, float *x, float *xv)
{
    *yaw = (float)(0.6 * sin(3 * t)); *yv = (float)(1.8 * cos(3 * t));       /* rapido: ~100 graus/s */
    *x = (float)(0.2 * sin(2 * t)); *xv = (float)(0.4 * cos(2 * t));
}
static void montar(uint8_t *b, uint32_t seq, uint32_t ses, uint64_t rel, double t)
{
    float y, yv, x, xv; verdade(t, &y, &yv, &x, &xv);
    uint16_t bits = 3, c = 0;
    float f[14] = {x, 1.6f, 0, 0, sinf(y / 2), 0, cosf(y / 2), xv, 0, 0, 0, yv, 0, 0.063f};
    memcpy(b, "FAN1", 4); memcpy(b + 4, &seq, 4); memcpy(b + 8, &ses, 4); memcpy(b + 12, &bits, 2);
    memcpy(b + 14, &c, 2); memcpy(b + 16, &rel, 8); memcpy(b + 24, f, 56);
}

int main(int argc, char **argv)
{
    uint8_t b[80], r[16];
    fan_pose p;
    if (argc > 2 && !strcmp(argv[1], "rede")) {
        real = 1;
        if (cab_rede_iniciar(argv[2])) return 1;
        fan_set_cabeca(cab_pose);
        fan_set_controles(cab_controle_at);
        setvbuf(stdout, NULL, _IOLBF, 0);
        for (int i = 0; i < 12; i++) {
            sleep(1); cab_estado e; cab_ler(&e); fan_pose_at(0, &p);
            fan_controle c[2]; fan_controle_at(0, 0, &c[0]); fan_controle_at(1, 0, &c[1]);
            fan_scePadVrControllerSetVibration(FAN_PAD_HANDLE + 1, i % 2 ? 128 : 0);
            fan_quadro qd = {.quadro = (uint64_t)i, .quat = {0, 0, 0, 1}, .tan = {{1, 1, 1, 1}}}; cab_quadro(&qd);
            for (int m = 0; m < 2; m++) printf("  %s ligado %d rastreado %d botoes %x gatilho %d stick %d %d pos %.2f %.2f %.2f\n", m ? "dir" : "esq",
                c[m].conectado, c[m].rastreado, c[m].botoes, c[m].gatilho, c[m].stick[0], c[m].stick[1], c[m].pos[0], c[m].pos[1], c[m].pos[2]);
            printf("recebidos %llu perdidos %llu recusados %llu centralizar %u vao %.1f ms viva %d giro %.1f pos %.2f %.2f %.2f\n",
                (unsigned long long)e.recebidos, (unsigned long long)e.perdidos, (unsigned long long)e.recusados, e.centralizar,
                e.maior_vao_us / 1000.0, e.viva, 2 * atan2f(p.quat[1], p.quat[3]) * 57.29578, p.pos[0], p.pos[1], p.pos[2]);
        }
        return 0;
    }
    now = 9000000000ull;                       /* PS5 ligado ha 2,5 h; o relogio do Quest e outro */
    CHECK(cab_pose(now, &p) == 0);
    fan_set_cabeca(cab_pose);
    fan_pose_at(now, &p); CHECK(p.pos[1] == 1.6f);          /* sem Quest: a onda */
    const uint64_t ini = now;
    double pior = 0, pior_x = 0;
    srand(1);
    uint32_t seq = 0;
    for (int i = 0; i < 72 * 30; i++) {
        const uint64_t env = (uint64_t)i * 13889;
        seq++;
        if (rand() % 50 == 0) continue;                     /* 2% perdidos */
        now = ini + env + 2000 + (uint64_t)(rand() % 6000);  /* 2 a 8 ms de rede */
        montar(b, seq, 7, 500 + env, (double)env / 1e6);
        CHECK(cab_pacote(b, 80, now, r) == 1 && !memcmp(r, "FANR", 4) && !memcmp(r + 4, &seq, 4));
        CHECK(cab_pacote(b, 80, now, r) == 0);              /* repetido */
        if (i < 72) continue;
        const uint64_t alvo = now + 30000;                  /* o quadro aparece 30 ms depois */
        fan_pose_at(alvo, &p);
        float y, yv, x, xv; verdade((double)(alvo - ini - 2000) / 1e6, &y, &yv, &x, &xv);
        const double e = fabs(2 * atan2f(p.quat[1], p.quat[3]) - y) * 57.29578;
        if (e > pior) pior = e;
        if (fabs(p.pos[0] - x) > pior_x) pior_x = fabs(p.pos[0] - x);
        CHECK(fabsf(sqrtf(p.eye_quat[0][0]*p.eye_quat[0][0]+p.eye_quat[0][1]*p.eye_quat[0][1]+p.eye_quat[0][2]*p.eye_quat[0][2]+p.eye_quat[0][3]*p.eye_quat[0][3]) - 1) < 1e-3f);
    }
    CHECK(pior < 0.5 && pior_x < 0.005);
    /* os controles: botoes, pose, vibracao, silencio */
    {
        fan_set_controles(cab_controle_at);
        uint8_t m[80] = {0}, st[0x68], gp[0x20] = {0x20}, res[0xa0];
        const int32_t esq = fan_scePadOpen(1, 3, 0, NULL), dir = fan_scePadOpen(1, 4, 0, NULL);
        CHECK(esq >= 0 && dir >= 0 && esq != dir && fan_scePadOpen(1, 0, 0, NULL) < 0);
        CHECK(fan_sceVrTracker2RegisterDevice(2, esq) == 0 && fan_sceVrTracker2RegisterDevice(1, dir) == 0 && fan_sceVrTracker2RegisterDevice(1, esq) != 0);
        CHECK(fan_scePadVrControllerReadState(dir, st) == 0 && !st[0x40] && st[4] == 128);
        const uint32_t sm = 9, ses = 7; const uint16_t bits = 7; const uint64_t rel = now - ini - 2000 + 500;
        const float f[13] = {0.3f, 1.2f, -0.4f, 0, 0, 0, 1, 1.0f, 0, 0, 0, 0, 0};
        memcpy(m, "FANC", 4); memcpy(m + 4, &sm, 4); memcpy(m + 8, &ses, 4); memcpy(m + 12, &bits, 2);
        m[14] = 4 | 32; m[15] = 1; memcpy(m + 16, &rel, 8); memcpy(m + 24, f, sizeof f);
        m[76] = 200; m[77] = 255; m[78] = 255; m[79] = 1;
        CHECK(cab_controle(m, 80, now) == 1 && cab_controle(m, 80, now) == 0);
        uint32_t bt, tq, vale; CHECK(fan_scePadVrControllerReadState(dir, st) == 0);
        memcpy(&bt, st, 4); memcpy(&tq, st + 12, 4);
        CHECK(bt == (FAN_BT_XIS | FAN_BT_OPTIONS | FAN_BT_R2 | FAN_BT_R1) && tq == FAN_BT_R2);
        CHECK(st[4] == 255 && st[5] == 1 && st[8] == 0 && st[9] == 200 && st[0x40] == 1);
        CHECK(fan_scePadVrControllerReadState(esq, st) == 0 && !st[0x40]);
        const uint64_t depois = now + 20000;
        memcpy(gp + 4, &dir, 4); memcpy(gp + 16, &depois, 8);
        CHECK(fan_sceVrTracker2GetResult(gp, res) == 0);
        float pos[3], q[4], v[3]; const float tras[3] = {0, 0, -1};
        memcpy(&vale, res + 4, 4); memcpy(pos, res + 0x60, 12); memcpy(q, res + 0x70, 16);
        CHECK(vale == 1 && fabsf(pos[0] - 0.365f) < 0.003f && pos[1] == 1.2f);   /* 1 m/s, 20 ms adiante + 45 da imagem (MAO_ADIANTE_US) */
        fan_qrot(q, tras, v); CHECK(fabsf(asinf(v[1]) * 57.29578f + 32.0f) < 0.1f);  /* 32 graus abaixo da mira */
        CHECK(fan_scePadVrControllerSetVibration(dir, 200) == 0 && fan_scePadVrControllerSetVibration(dir, 0) == 0);
        CHECK(fan_vibracao(1) == 200 && fan_vibracao(1) == 0 && fan_vibracao(0) == 0);   /* o toque curto nao se perde */
        const uint32_t s2 = 10, outra = 99; memcpy(m + 4, &s2, 4); memcpy(m + 8, &outra, 4); CHECK(cab_controle(m, 80, now) == 0);
        memcpy(m + 8, &ses, 4); memset(m + 24, 0xff, 4); CHECK(cab_controle(m, 80, now) == 0);     /* NaN */
        now += 600000; CHECK(fan_scePadVrControllerReadState(dir, st) == 0 && !st[0x40] && !st[1] && !st[9]);
        now -= 600000;
    }
    cab_estado e; cab_ler(&e);
    CHECK(e.viva && e.perdidos > 10 && e.perdidos < 90 && e.maior_vao_us > 14000);
    /* lixo */
    montar(b, ++seq, 7, 1, 0); CHECK(cab_pacote(b, 79, now, r) == 0);
    montar(b, seq, 7, 1, 0); memset(b + 36, 0xff, 4); CHECK(cab_pacote(b, 80, now, r) == 0);   /* NaN */
    montar(b, seq, 7, 1, 0); memset(b + 36, 0, 16); CHECK(cab_pacote(b, 80, now, r) == 0);     /* giro nulo */
    montar(b, 1, 8, 1, 0); CHECK(cab_pacote(b, 80, now, r) == 0);                               /* outro com este vivo */
    now += 600000; cab_ler(&e); CHECK(!e.viva);
    fan_pose a, c; fan_pose_at(now, &a); fan_pose_at(now + 900000, &c); CHECK(!memcmp(&a, &c, sizeof a));  /* parada */
    CHECK(cab_pacote(b, 80, now, r) == 1); cab_ler(&e); CHECK(e.sessao == 8 && e.recebidos == 1);
    /* o aviso de centralizado: so quando a pessoa pede, uma vez por pedido; nem na sessao nova, nem quando o jogo pede */
    {
        const uint16_t pedido = 1;
        CHECK(cab_avisar_centro() == 0);
        cab_centrar();
        now += 10000; montar(b, 2, 8, 10001, 0); CHECK(cab_pacote(b, 80, now, r) == 1 && cab_avisar_centro() == 0);
        now += 10000; montar(b, 3, 8, 20001, 0); memcpy(b + 14, &pedido, 2); CHECK(cab_pacote(b, 80, now, r) == 1);
        CHECK(cab_avisar_centro() == 1 && cab_avisar_centro() == 0);
        now += 10000; montar(b, 4, 8, 30001, 0); memcpy(b + 14, &pedido, 2); CHECK(cab_pacote(b, 80, now, r) == 1 && cab_avisar_centro() == 0);
        now += 10000; montar(b, 5, 8, 40001, 0); CHECK(cab_pacote(b, 80, now, r) == 1 && cab_avisar_centro() == 1);
        now += 600000;
    }
    /* o centro: a pessoa de lado, longe da origem, vira o meio do jogo olhando para a frente */
    {
        const float lado[3] = {1.5f, 1.3f, -2.0f};
        const double grau = 3.14159265 / 180;
        const uint32_t antes = c.centro;
        for (int g = -170; g <= 180; g += 35) {
            const float qg[4] = {0, (float)sin(g * grau / 2), 0, (float)cos(g * grau / 2)};
            const uint16_t pede = (uint16_t)(g + 1000);
            static uint32_t sq = 100;
            sq++;
            montar(b, sq, 8, 1 + sq * 1000, 0);
            memcpy(b + 14, &pede, 2); memcpy(b + 24, lado, 12); memcpy(b + 36, qg, 16); memset(b + 52, 0, 24);
            now += 1000;
            CHECK(cab_pacote(b, 80, now, r) == 1);
            fan_pose_at(now, &p);
            CHECK(fabsf(p.pos[0]) < 1e-4f && p.pos[1] == 1.3f && fabsf(p.pos[2]) < 1e-4f && fabsf(fabsf(p.quat[3]) - 1) < 1e-4f);
            CHECK(p.centro > antes);
            float vp[3] = {0, 1.3f, -1}, vq[4] = {0, 0, 0, 1};   /* um metro a frente no jogo */
            cab_volta(vp, vq);
            CHECK(fabs(vp[0] - (1.5 - sin(g * grau))) < 1e-3 && fabs(vp[2] - (-2.0 - cos(g * grau))) < 1e-3);
            CHECK(fabsf(fabsf(vq[1] * qg[1] + vq[3] * qg[3]) - 1) < 1e-4f);
        }
        uint8_t rr[0x100], gg[0x20] = {0x20};
        const int32_t h = FAN_HMD_HANDLE;
        memcpy(gg + 4, &h, 4); memcpy(gg + 16, &now, 8);
        uint32_t conta = 0;
        for (int i = 0; i < 2; i++) CHECK(fan_sceVrTracker2GetResult(gg, rr) == 0);
        memcpy(&conta, rr + 8, 4);
        CHECK(conta == p.centro);
        /* jogo sentado: a altura conta a partir dos olhos ao centralizar, para a cabeca, as maos e a volta ao Quest */
        const float sobe[3] = {1.5f, 1.5f, -2.0f};
        float y; int qual = 0; float onde[16];
        CHECK(fan_sceVrTracker2GetCoordinateSystem(&qual) == 0 && qual == 2);
        CHECK(fan_sceVrTracker2SetCoordinateSystem(3) != 0 && fan_sceVrTracker2SetCoordinateSystem(1) == 0);
        CHECK(fan_sceVrTracker2GetResult(gg, rr) == 0); memcpy(&y, rr + 0x64, 4); CHECK(fabsf(y) < 1e-4f);
        memcpy(&y, rr + 0xa4, 4); CHECK(fabsf(y) < 1e-4f);
        CHECK(fan_sceVrTracker2LocateCoordinateSystem(0, onde) == 0 && fabsf(onde[1] + 1.3f) < 1e-4f && onde[7] == 1);
        CHECK(fan_sceVrTracker2LocateCoordinateSystem(1, onde) == 0 && onde[1] == 0);
        montar(b, 900, 8, 900000, 0); memcpy(b + 14, &(uint16_t){1180}, 2); memcpy(b + 24, sobe, 12); memset(b + 52, 0, 24); now += 1000;
        CHECK(cab_pacote(b, 80, now, r) == 1);
        fan_pose_at(now, &p); CHECK(fabsf(p.pos[1] - 0.2f) < 1e-4f);          /* levantou 20 cm */
        float vp[3] = {0, p.pos[1], 0}, vq[4] = {0, 0, 0, 1};
        cab_volta(vp, vq); CHECK(fabsf(vp[1] - 1.5f) < 1e-4f);
        uint8_t m[80] = {0}; fan_controle mao;
        const uint32_t sm = 1, ses = 8; const uint16_t bits = 7; const uint64_t rel = 900000;
        const float f[13] = {1.5f, 1.0f, -2.0f, 0, 0, 0, 1};
        memcpy(m, "FANC", 4); memcpy(m + 4, &sm, 4); memcpy(m + 8, &ses, 4); memcpy(m + 12, &bits, 2); memcpy(m + 16, &rel, 8); memcpy(m + 24, f, sizeof f);
        CHECK(cab_controle(m, 80, now) == 1); fan_controle_at(1, now, &mao); CHECK(mao.rastreado && fabsf(mao.pos[1] + 0.3f) < 1e-4f);
        CHECK(fan_sceVrTracker2SetCoordinateSystem(2) == 0);                    /* de volta ao chao */
        fan_pose_at(now, &p); CHECK(fabsf(p.pos[1] - 1.5f) < 1e-4f);
        fan_controle_at(1, now, &mao); CHECK(fabsf(mao.pos[1] - 1.0f) < 1e-4f);
        uint32_t ini_t[18] = {0x48};
        CHECK(fan_sceVrTracker2Initialize(ini_t) == 0 && fan_coordenadas == 2);
        ini_t[13] = 1; CHECK(fan_sceVrTracker2Initialize(ini_t) == 0 && fan_coordenadas == 1);
        fan_coordenadas = 2;
        CHECK(fan_sceVrTracker2GetPlayAreaBoundaryGeometry(rr) == (int)0x8A740021 && fan_sceVrTracker2GetPlayAreaOrientedBoundingBox(rr) == (int)0x8A740021);
    }
    {   /* bare hands: a palm lands where a controller at the same place does, and goes when it is not seen */
        static uint32_t head = 5000;
        uint8_t m[80] = {0}, c[80] = {0};
        const uint32_t ses = 8;
        uint32_t sq = 1;
        uint16_t both = 3, left = 1, hb = 7;
        const float palms[6] = {1.4f, 1.0f, -2.3f, 1.6f, 1.1f, -2.3f};
        const float grip[7] = {1.6f, 1.1f, -2.3f, 0, 0, 0, 1};
        float a[3], z[3];
        fan_controle k;
        now += 10000000;
        const uint32_t centred = cab_centre_count();
        montar(b, ++head, ses, 11000000, 0.4); CHECK(cab_pacote(b, 80, now, r) == 1 && cab_centre_count() == centred + 1);   /* centred anew, turned and off to a side */
        CHECK(cab_palm_at(0, a) == 0 && cab_palm_at(1, a) == 0);
        memcpy(m, "FANP", 4); memcpy(m + 4, &sq, 4); memcpy(m + 8, &ses, 4); memcpy(m + 12, &both, 2); memcpy(m + 24, palms, 24);
        CHECK(cab_palms(m, 80, now) == 1 && cab_palms(m, 80, now) == 0);                 /* the same one again */
        CHECK(cab_palm_at(0, a) == 1 && cab_palm_at(1, z) == 1);
        const uint32_t cs = 90; const uint64_t rel = 11000000;
        memcpy(c, "FANC", 4); memcpy(c + 4, &cs, 4); memcpy(c + 8, &ses, 4); memcpy(c + 12, &hb, 2); memcpy(c + 16, &rel, 8); memcpy(c + 24, grip, 28);
        CHECK(cab_controle(c, 80, now) == 1); fan_controle_at(1, now, &k);
        for (int i = 0; i < 3; i++) CHECK(fabsf(k.pos[i] - z[i]) < 1e-4f);
        CHECK(fabsf(sqrtf((a[0] - z[0]) * (a[0] - z[0]) + (a[1] - z[1]) * (a[1] - z[1]) + (a[2] - z[2]) * (a[2] - z[2])) - 0.2236f) < 1e-3f);
        float back[3], bq[4] = {0, 0, 0, 1}; memcpy(back, z, 12); cab_volta(back, bq);
        for (int i = 0; i < 3; i++) CHECK(fabsf(back[i] - palms[3 + i]) < 1e-4f);
        now += 100000; sq = 2; memcpy(m + 4, &sq, 4); memcpy(m + 12, &left, 2); CHECK(cab_palms(m, 80, now) == 1);
        now += 60000; CHECK(cab_palm_at(0, a) == 1 && cab_palm_at(1, a) == 0);           /* the right one unseen for 160 ms */
        now += 100000; CHECK(cab_palm_at(0, a) == 0);
        sq = 1; memcpy(m + 4, &sq, 4); CHECK(cab_palms(m, 80, now) == 0);                /* late */
        sq = 3; memcpy(m + 4, &sq, 4); memset(m + 24, 0xff, 4); CHECK(cab_palms(m, 80, now) == 0 && cab_palm_at(0, a) == 0);   /* NaN */
        memcpy(m + 24, palms, 24); CHECK(cab_palms(m, 79, now) == 0);
        const uint32_t other = 99; memcpy(m + 8, &other, 4); CHECK(cab_palms(m, 80, now) == 0);
        memcpy(m + 8, &ses, 4); CHECK(cab_palms(m, 80, now) == 1);
    }
    printf("%s: pior erro de previsao %.2f graus e %.1f mm, com 100 graus/s, 30 ms adiante e 2%% de perda\n", fails ? "FALHOU" : "OK", pior, pior_x * 1000);
    return fails != 0;
}
