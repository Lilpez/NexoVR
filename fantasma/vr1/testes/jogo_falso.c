/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * Um jogo de PS VR1 de mentira: carrega o agente DE VERDADE (build/vr1/agent/build/agent.elf, o que vai dentro do
 * NexoVR-VR1.elf), da a ele um sistema de PS4 simulado e entrega quadros pela porta do PS VR. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <time.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
#include "../ghost/ps4/agent/agent.h"
#include "../ghost/ps4/agent/psvr1.h"
#include "../../build/vr1/gpu_yuv.h"
void placa_linha(int yuv, const void *k, int y, int w);
extern int ruim;
static u8 *M; static Elf64_Sym *S; static const char *N; static size_t NS;
static void *acha(const char *n, int precisa)
{
    for (size_t i = 0; i < NS; i++) if (!strcmp(N + S[i].st_name, n) && S[i].st_shndx) return M + S[i].st_value;
    if (precisa) printf("ERRO: o agente nao tem %s\n", n), exit(1);
    return 0;
}
static u64 us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); static u64 z; u64 v = t.tv_sec * 1000000ull + t.tv_nsec / 1000; if (!z) z = v - 5000000; return v - z; }

/* ---- o sistema ---- */
/* a placa falsa e lenta: as esperas curtas do agente duram mais, para ele nao desistir dela */
static int k_dormir(u32 u) { if (u <= 50) u = 500; return usleep(u), 0; }
static int k_linha(void *t, void *a, void *(*f)(void *), void *x, const char *n) { (void)a; (void)n; pthread_t p; pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 256 * 1024); int r = pthread_create(&p, &at, f, x); if (t) *(pthread_t *)t = p; return r; }
static int zero(void) { return 0; }
static int k_recusa(void) { return (int)0x80020016; }
#define DM 0x140000000ull
static int s_fdm; static u64 s_livre = DM, s_tirado[64][2]; static int s_nt;
static u64 k_total(void) { return DM; }
#define EX 0x4140000000ull                       /* o pedaco acima do jogo, como no PS5 */
static u64 s_livre_ex = EX + (512ull << 20);
static int k_aloca(int64_t a, int64_t b, size_t n, size_t al, int tipo, int64_t *o) { if ((u64)a >= EX) { if (tipo) return (int)0x80020016; u64 v = ((u64)b < s_livre_ex ? (u64)b : s_livre_ex) - n; if (v < EX) return -1; s_livre_ex = v; *o = v; return 0; } if (tipo != 0 && tipo != 3 && tipo != 10) printf("AVISO: tipo de memoria %d\n", tipo); u64 v = (s_livre - n) & ~(u64)((al ? al : 1) - 1); s_livre = v; *o = v; s_tirado[s_nt % 64][0] = v, s_tirado[s_nt++ % 64][1] = n; return 0; }
static int k_mapa(void **va, size_t n, int p, int f, int64_t o, size_t al) { (void)p; (void)f; u8 *m = mmap(0, n + al, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0); m = (u8 *)(((u64)m + al - 1) & ~(u64)(al - 1)); *va = mmap(m, n, 3, MAP_SHARED | MAP_FIXED, s_fdm, (u64)o >= EX ? o - EX + DM : (u64)o); return *va == MAP_FAILED ? -1 : 0; }
static int k_sobra(int64_t a, int64_t b, size_t al, int64_t *o, size_t *n) { (void)b; (void)al; if (o) *o = a; if (n) *n = (u64)a >= EX ? s_livre_ex - EX : s_livre; return 0; }
static int k_flex(size_t *n) { *n = 64 << 20; return 0; }
static int k_usuario(int *u) { *u = 0x10000000; return 0; }
static const char *s_falta[400]; static u8 s_dita[400];
static u64 falta(void) { u64 i; __asm__("mov %%rax, %0" : "=r"(i)); if (!s_dita[i]) s_dita[i] = 1, printf("   (sistema falso: %s nao existe aqui)\n", s_falta[i]); return (u64)-1; }

/* ---- a rede: numeros do FreeBSD para os do Linux ---- */
static int freebsd(int e) { return e == EINPROGRESS ? 36 : e == EAGAIN ? 35 : e == ECONNREFUSED ? 61 : e == EPIPE ? 32 : e; }
static __thread int s_erro;
static int *k_erro(void) { return &s_erro; }
#define R(x) ({ long r_ = (x); if (r_ < 0) s_erro = freebsd(errno); r_; })
static int k_socket(int a, int b, int c) { return R(socket(a, b, c)); }
static int k_connect(int f, const u8 *a, u32 n) { (void)n; struct sockaddr_in s = {.sin_family = a[1]}; memcpy(&s.sin_port, a + 2, 6); return R(connect(f, (void *)&s, sizeof s)); }
static int k_setopt(int f, int a, int b, const void *c, u32 n)
{
    if (a == 0xffff && b == 0x1200) { int g = fcntl(f, F_GETFL); return fcntl(f, F_SETFL, *(int *)c ? g | O_NONBLOCK : g & ~O_NONBLOCK); }
    if (a == 0xffff) { b = b == 0x1001 ? SO_SNDBUF : b == 0x1002 ? SO_RCVBUF : b == 0x80 ? SO_LINGER : -1; a = SOL_SOCKET; if (b < 0) return 0; }
    return R(setsockopt(f, a, b, c, n));
}
static int k_getopt(int f, int a, int b, void *c, u32 *n) { if (a == 0xffff && b == 0x1007) { socklen_t k = 4; int r = getsockopt(f, SOL_SOCKET, SO_ERROR, c, &k); *(int *)c = *(int *)c ? freebsd(*(int *)c) : 0; *n = 4; return r; } return -1; }
static int k_fcntl(int f, int c, long v) { return c == 3 ? (fcntl(f, F_GETFL) & O_NONBLOCK ? 4 : 0) : c == 4 ? fcntl(f, F_SETFL, v & 4 ? O_NONBLOCK : 0) : -1; }
static int sinais(int x) { return (x & 0x80 ? MSG_DONTWAIT : 0) | MSG_NOSIGNAL; }
static int64_t k_send(int f, const void *b, size_t n, int x) { return R(send(f, b, n, sinais(x))); }
static int64_t k_recv(int f, void *b, size_t n, int x) { return R(recv(f, b, n, sinais(x))); }
static int k_poll(void *p, u32 n, int t) { return R(poll(p, n, t)); }
static int k_close(int f) { return close(f); }

/* ---- o chip de video ---- */
#include "chip_falso.c"
static int s_com_chip, s_pedido[2];
static int k_carrega(const char *p, u64 a, const void *b, u32 f, void *o, s32 *r) { (void)a; (void)b; (void)f; (void)o; (void)r; printf("   (sistema falso: carregar %s)\n", p); return !s_com_chip ? -1 : strstr(p, "Venc") && s_pedido[1] ? 0x114 : strstr(p, "Arbitrator") && s_pedido[0] ? 0x112 : -1; }

/* ---- a placa ---- */
static struct { u32 *fila; volatile u32 *rptr; u32 dw; volatile u32 wp; } q;
static int s_lento, s_voltas, s_yuv, s_comp;
static int k_mapa_fila(u32 p, u32 f, void *r, u32 dw, void *rp) { printf("   (placa falsa: fila %u/%u, %u palavras)\n", p, f, dw); if ((u64)r & 255) return -1; q.fila = r, q.dw = dw, q.rptr = rp; return 0x301; }
static int k_sino(u32 v, u32 wp) { if (v != 0x301 || wp >= q.dw) { printf("ERRO: sino %x %u\n", v, wp); exit(1); } q.wp = wp; return 0; }
static void *placa(void *x)
{
    (void)x; u32 r = 0, reg[0x400] = {0};
    for (;;) {
        while (!q.fila || r == q.wp) usleep(30);
        u32 c[32]; const u32 h = q.fila[r], n = (h >> 16 & 0x3fff) + 2, op = h >> 8 & 0xff;
        if (h >> 30 != 3 || (n > 32 && op != 0x10)) { printf("ERRO: comando 0x%08x na posicao %u\n", h, r); exit(1); }
        for (u32 i = 0; i < n && i < 32; i++) c[i] = q.fila[(r + i) % q.dw];
        if (op == 0x76) for (u32 i = 2; i < n; i++) reg[(c[1] + i - 2) & 0x3ff] = c[i];
        else if (op == 0x15) {
            const u32 *prog = (u32 *)(((u64)reg[0x20d] << 32 | reg[0x20c]) << 8);
            const void *k = (void *)((u64)reg[0x241] << 32 | reg[0x240]);
            const int yuv = !memcmp(prog, k_yuv, sizeof k_yuv), w = c[1] * 8, a = c[2] * 8;
            #pragma omp parallel for schedule(dynamic, 16)
            for (int y = 0; y < a; y++) placa_linha(yuv, k, y, w);
            if (yuv) s_yuv++; else s_comp++;
        } else if (op == 0x49) { if (s_lento) usleep(s_lento); __sync_synchronize(); *(u32 *)((u64)c[4] << 32 | c[3]) = c[5]; }
        if (r + n >= q.dw) s_voltas++;
        r = (r + n) % q.dw; *q.rptr = r;
    }
}
static void por(const char *n, void *f) { *(void **)acha(n, 1) = f; }

/* ---- o jogo ---- */
static void *diario(void *x)
{
    (void)x; struct agent_shared *g = acha("g_shared", 1); u64 lido = 0;
    for (;; usleep(1000)) {
        const u64 w = g->log_wpos;
        for (; lido < w; lido++) putchar(g->log[lido % LOG_SIZE]);
        if (g->cmd_ack != g->cmd_seq) {
            if (g->cmd == CMD_STAGE && g->cmd_arg[0] >= 5 && g->cmd_arg[0] < 7 && !g->cmd_arg[1]) s_pedido[g->cmd_arg[0] - 5] = 1;
            if (g->cmd == CMD_RESOLVE && s_com_chip && s_pedido[1]) {
#define V(n, f) *(void **)acha("r_" n, 1) = (void *)f;
                V("sceResourceArbitratorSetCallback", c_ouvir) V("sceResourceArbitratorClearCallback", c_calar) V("sceResourceArbitratorChangeState", c_mudar)
                V("sceVencQueryPreset", c_receita) V("sceVencQueryHeader", c_cab) V("sceVencQueryMemorySize", c_mem) V("sceVencCreateEncoder", c_criar)
                V("sceVencDeleteEncoder", c_apagar) V("sceVencStartEncode", c_nada) V("sceVencStopEncode", c_nada) V("sceVencMapMemory", c_nada)
                V("sceVencUnmapMemory", c_nada) V("sceVencSetDecodedFrame", c_por) V("sceVencGetCoded", c_tirar) V("sceVencGetConfig", c_ler) V("sceVencSetConfig", c_gravar)
            }
        }
        if (g->cmd_ack != g->cmd_seq) g->cmd_ack = g->cmd_seq;   /* o injetor atende na hora */
        fflush(stdout);
    }
}
static void *sinc(void *x) { (void)x; int (*f)(void) = acha("agent_tick", 1); for (;; usleep(8000)) f(); }

static const char *onde(u64 a) { static char o[200]; const char *b = "fora do agente"; u64 q = 0; a -= (u64)M; for (size_t i = 0; i < NS; i++) if (ELF64_ST_TYPE(S[i].st_info) == STT_FUNC && S[i].st_value <= a && S[i].st_value > q && a < 0x200000) q = S[i].st_value, b = N + S[i].st_name; snprintf(o, sizeof o, "%s+0x%lx", b, a - q); return o; }
static void caiu(int n, siginfo_t *si, void *c)
{
    const greg_t *g = ((ucontext_t *)c)->uc_mcontext.gregs; usleep(20000);
    printf("ERRO: caiu (sinal %d, endereco %p) em %s\n", n, si->si_addr, onde(g[REG_RIP]));
    if (!g[REG_RIP]) printf("   chamada vazia, de %s\n", onde(*(u64 *)g[REG_RSP]));
    u64 *f = (u64 *)g[REG_RBP]; for (int i = 0; i < 6 && f && !((u64)f & 7) && (u64)f > 4096; i++) { printf("   de %s\n", onde(f[1])); u64 *p = (u64 *)f[0]; if (p <= f) break; f = p; }
    fflush(stdout); _exit(3);
}

int main(int argc, char **argv)
{
    const int seg = argc > 1 ? atoi(argv[1]) : 12, tela = argc > 2 && !strcmp(argv[2], "tela");
    s_com_chip = argc > 2 && !strcmp(argv[2], "chip");
    s_lento = getenv("LENTO") ? atoi(getenv("LENTO")) : 0;
    struct sigaction sa = {.sa_sigaction = caiu, .sa_flags = SA_SIGINFO}; sigaction(SIGSEGV, &sa, 0); sigaction(SIGILL, &sa, 0); sigaction(SIGFPE, &sa, 0);
    int fd = open("build/vr1/agent/build/agent.elf", O_RDONLY); off_t t = lseek(fd, 0, SEEK_END);
    u8 *E = mmap(0, t, PROT_READ, MAP_PRIVATE, fd, 0); Elf64_Ehdr *h = (void *)E; Elf64_Phdr *p = (void *)(E + h->e_phoff);
    size_t fim = 0; for (int i = 0; i < h->e_phnum; i++) if (p[i].p_type == PT_LOAD && p[i].p_vaddr + p[i].p_memsz > fim) fim = p[i].p_vaddr + p[i].p_memsz;
    M = mmap(0, fim, 7, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    for (int i = 0; i < h->e_phnum; i++) if (p[i].p_type == PT_LOAD) memcpy(M + p[i].p_vaddr, E + p[i].p_offset, p[i].p_filesz);
    Elf64_Shdr *s = (void *)(E + h->e_shoff);
    for (int i = 0; i < h->e_shnum; i++) {
        if (s[i].sh_type == SHT_RELA) for (Elf64_Rela *r = (void *)(E + s[i].sh_offset); (u8 *)r < E + s[i].sh_offset + s[i].sh_size; r++) { if (ELF64_R_TYPE(r->r_info) != R_X86_64_RELATIVE) return printf("ERRO: relocacao\n"), 1; *(u64 *)(M + r->r_offset) = (u64)M + r->r_addend; }
        if (s[i].sh_type == SHT_SYMTAB) S = (void *)(E + s[i].sh_offset), NS = s[i].sh_size / sizeof *S, N = (char *)E + s[s[i].sh_link].sh_offset;
    }
    s_fdm = memfd_create("dm", 0); if (ftruncate(s_fdm, DM + (512ull << 20))) return 1;
    /* o que o jogo ja tem carregado: tudo menos o PS VR2 e o que e so do PS5 */
    struct agent_header *hdr = acha("tgovr_hdr", 1);
    struct agent_import *im = hdr->imports;
    const u32 nim = hdr->nimports; u8 *tr = mmap(0, 65536, 7, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    for (u32 i = 0; i < nim; i++) {
        const char *n = "?"; for (size_t j = 0; j < NS; j++) if (ELF64_ST_TYPE(S[j].st_info) == STT_OBJECT && M + S[j].st_value == (u8 *)im[i].slot) n = N + S[j].st_name;
        s_falta[i] = n;
        if (strstr(n, "Hmd2") || strstr(n, "Tracker2") || strstr(n, "Agc") || strstr(n, "VrHand") || strstr(n, "Videodec2") || strstr(n, "PadVr") || strstr(n, "Neo")) continue;
        u8 *b = tr + i * 32; b[0] = 0xb8; memcpy(b + 1, &i, 4); b[5] = 0x49; b[6] = 0xbb; void *f = falta; memcpy(b + 7, &f, 8); b[15] = 0x41, b[16] = 0xff, b[17] = 0xe3;
        *im[i].slot = b;
    }
    u32 nh = 0; for (size_t i = 0; i < NS; i++) if (!strcmp(N + S[i].st_name, "g_hooks")) nh = S[i].st_size / sizeof(struct agent_hook);
    /* e as funcoes do PS4 que o proprio jogo importa e o agente intercepta */
    for (u32 i = 0; i < nh; i++) {
        const char *n = "?"; for (size_t j = 0; j < NS; j++) if (hdr->hooks[i].orig && M + S[j].st_value == (u8 *)hdr->hooks[i].orig && ELF64_ST_TYPE(S[j].st_info) == STT_OBJECT) n = N + S[j].st_name;
        if (!hdr->hooks[i].orig || *hdr->hooks[i].orig || strstr(n, "sceGnm")) continue;
        *hdr->hooks[i].orig = strstr(n, "sceVideoOut") ? (void *)zero : 0;
    }
    static const char *nada[] = {"scePthreadAttrInit", "scePthreadAttrSetstacksize", "scePthreadAttrDestroy", "scePthreadAttrSetaffinity", "scePthreadAttrSetschedparam", "scePthreadAttrSetinheritsched", "sceKernelReleaseDirectMemory", "sceKernelMunmap", "sceKernelMprotect", "scePadOpen", "sceKernelIsPs4Process", "sceKernelAddUserEvent", "sceKernelTriggerUserEvent", "scePthreadSelf"};
    for (size_t i = 0; i < sizeof nada / sizeof *nada; i++) por(nada[i], zero);
    por("scePthreadCreate", k_linha), por("sceKernelUsleep", k_dormir), por("sceKernelGetProcessTime", us);
    por("sceKernelGetDirectMemorySize", k_total), por("sceKernelAllocateDirectMemory", k_aloca), por("sceKernelMapDirectMemory", k_mapa);
    por("sceKernelAvailableDirectMemorySize", k_sobra), por("sceKernelAvailableFlexibleMemorySize", k_flex), por("sceUserServiceGetInitialUser", k_usuario);
    por("sceKernelLoadStartModule", k_carrega), por("r_sceKernelVirtualQuery", c_vq), por("r_sceKernelMtypeprotect", k_recusa), por("r_sceKernelMprotect", zero), por("r_getpid", getpid);
    por("p_socket", k_socket), por("p_connect", k_connect), por("p_setsockopt", k_setopt), por("p_getsockopt", k_getopt), por("p_fcntl", k_fcntl);
    por("p_send", k_send), por("p_recv", k_recv), por("p_poll", k_poll), por("p_close", k_close), por("p_error", k_erro);
    por("p_MapComputeQueue", k_mapa_fila), por("p_DingDong", k_sino);
    hdr->quest_ip = htonl(INADDR_LOOPBACK); strcpy(hdr->title_id, "CUSA00000"); hdr->profile |= PROFILE_BILINEAR;   /* o filtro fino e lento demais no processador */
    pthread_t th; pthread_create(&th, 0, placa, 0); pthread_create(&th, 0, diario, 0);

    ((void (*)(void))acha("agent_boot", 1))();
    pthread_create(&th, 0, sinc, 0);
    /* um jogo comum: abre o visor, acompanha a cabeca, prepara a reprojecao e entrega quadros */
    ((int (*)(void *))acha("h_sceHmdInitialize", 1))(0);
    const int hmd = ((int (*)(int, int, int, void *))acha("h_sceHmdOpen", 1))(0x10000000, 0, 0, 0);
    ((int (*)(void *))acha("h_sceVrTrackerInit", 1))(0);
    ((int (*)(u32, int))acha("h_sceVrTrackerRegisterDevice", 1))(0, hmd);
    const int lenta = argc > 2 && !strcmp(argv[2], "lenta"), solta = lenta || (argc > 2 && !strcmp(argv[2], "solta")), acena = argc > 2 && !strcmp(argv[2], "acena");
    const int maos = solta || acena || (argc > 2 && !strcmp(argv[2], "maos")), pad = 0x4321;       /* a game that tracks its DualShock 4 */
    float pad_lo[2] = {1e9f, 1e9f}, pad_hi[2] = {-1e9f, -1e9f}, side_lo = 1e9f, side_hi = -1e9f, pad_end = 0; u32 pad_n = 0;
    if (maos) ((int (*)(u32, int))acha("h_sceVrTrackerRegisterDevice", 1))(1, pad);
    float fov[4]; ((int (*)(int, float *))acha("h_sceHmdGetFieldOfView", 1))(hmd, fov);
    static u8 mem[64]; u64 res[8] = {(u64)mem, (u64)mem};
    printf("ReprojectionInitialize -> %x\n", ((int (*)(void *, int, void *))acha("h_sceHmdReprojectionInitialize", 1))(res, 0, 0));
    ((int (*)(int, int, int, void *))acha("h_sceHmdReprojectionSetDisplayBuffers", 1))(1, 0, 1, 0);
    /* a cena: cada ponto diz a tangente em que esta; o azul diz o olho */
    enum { W = 1200, H = 1280, P = 1216 }; u32 *im2[2]; u32 T[2][8]; const float A = 1.30f;
    for (int e = 0; e < 2; e++) {
        im2[e] = mmap(0, P * H * 4 + 4096, 3, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            const u32 r = 30 + 195 * (x + .5f) / W, g = 30 + 195 * (y + .5f) / H, b = e ? 200 : 60;
            im2[e][y * P + x] = 0xff000000u | b << 16 | g << 8 | r;
        }
        u32 *t8 = T[e]; memset(t8, 0, 32); const u64 b = (u64)im2[e] >> 8;
        t8[0] = (u32)b, t8[1] = (u32)(b >> 32) | 10u << 20, t8[2] = (W - 1) | (H - 1) << 14 | 7u << 28, t8[3] = 4 | 5 << 3 | 6 << 6 | 7 << 9 | 8u << 20 | 9u << 28, t8[4] = (P - 1) << 13;
    }
    u32 samp[4] = {2 | 2 << 3 | 2 << 6, 0xfff << 12, 1 << 20 | 1 << 22, 0};
    static u64 rotulo[4] __attribute__((aligned(64)));
    int (*res_t)(void *, void *) = acha("h_sceVrTrackerGetResult", 1);
    int (*inicio)(void *, void *, int64_t, void *) = acha("h_sceHmdReprojectionStart", 1);
    int (*plano)(void *, int64_t, void *) = acha("h_sceHmdReprojectionStart2dVr", 1);
    const u64 t0 = us(); u32 n = 0;
    static u32 nada_cb[1500] = {3u << 30 | 1498u << 16 | 0x10u << 8};
    int cheia = 0;
    for (; us() - t0 < (u64)seg * 1000000; n++) {
        struct vrt_result r; struct vrt_get_result_param g = {.size = sizeof g, .handle = hmd, .user_frame_number = n, .prediction_time = us() + 16000};
        res_t(&g, &r);
        if (maos) {
            static float ds4[64]; ds4[6] = 1; ((u8 *)ds4)[0x4c] = 1;             /* the gamepad as libScePad reads it: level, still, connected */
            /* it turns and shakes when a hand moves it; the other hand letting go (4.4 to 5.2 s) only turns it */
            const float at = (us() - t0) / 1e6f, go = solta && at > 5.3f, jolt = at > 4.4f && at < 5.2f;
            ds4[8] = 1 + (go && !lenta ? .12f : .01f) * sinf(40 * at); ds4[10] = go ? (lenta ? .25f : .6f) : jolt ? .4f : .05f;
            ((void (*)(void *))acha("vr_pad_read", 1))(ds4);
            struct vrt_result p; struct vrt_get_result_param gp = {.size = sizeof gp, .handle = pad, .user_frame_number = n, .prediction_time = us() + 16000};
            const float t = (us() - t0) / 1e6f; res_t(&gp, &p); const struct vrt_pose *c = &p.pad.device_pose;
            if (!(n % 15)) printf("   pad at %.1f s: %.3f %.3f %.3f\n", t, c->px, c->py, c->pz);
            /* the hands (quest_falso.py) go up and down: both seen, then the right one alone, 30 cm */
            const int w = t > 3.5f && t < 4.9f ? 0 : t > (lenta ? 6.2f : solta ? 5.9f : 5.3f) && t < (solta ? 8.5f : 7.4f) ? 1 : -1;
            if (w >= 0) {
                if (c->py > pad_hi[w]) pad_hi[w] = c->py;
                if (c->py < pad_lo[w]) pad_lo[w] = c->py;
                if (c->px > side_hi) side_hi = c->px;
                if (c->px < side_lo) side_lo = c->px;
            }
            pad_end = c->py, pad_n++;
        }
        const struct vrt_pose *d = &r.hmd.device_pose;
        struct hmd_tracker_state ts = {{d->px, d->py, d->pz}, {d->qx, d->qy, d->qz, d->qw}, 0, us(), us(), n, 0};
        /* enche a fila de "nada" uma vez, para a volta dela acontecer no meio da prova */
        if (!cheia && s_yuv > 3) { cheia = 1; for (int i = 0; i < 9; i++) if (((int (*)(const u32 *, u32))acha("gen1_submit_acb", 1))(nada_cb, 1500)) printf("ERRO: a fila recusou\n"); }
        const u32 k = n & 3; int rc;
        rotulo[k] = 1;                       /* o quadro ja esta pronto; o visor zera quando larga dele */
        if (tela) {
            struct hmd_2dvr_param p2 = {.texture = T[0], .sampler = samp, .frame_label = &rotulo[k], .latency_us = 4000};
            rc = plano(&p2, n, 0);
        } else {
            const struct hmd_eye_uv uv = {1 / (2 * A), 1 / (2 * A), .5f, .5f};
            struct hmd_reprojection_param p1 = {.texture = {T[0], T[1]}, .sampler = samp, .uv = {uv, uv}, .frame_label = &rotulo[k], .latency_us = 4000};
            rc = inicio(&p1, &ts, n, 0);
        }
        if (rc && n < 3) printf("ERRO: o jogo recebeu 0x%x\n", rc);
        usleep(16000);
    }
    usleep(300000);
    printf("JOGO: %u quadros; placa: %d montagens, %d imagens, %d voltas na fila, %d leituras fora; memoria tirada do jogo %lu MB; chip: %d aberto, %d quadros\n", n, s_comp, s_yuv, s_voltas, ruim, (unsigned long)(DM - s_livre) >> 20, s_chip_abertos, s_chip_quadros);
    if (maos) {
        const int certo = acena ? pad_n > 100 && pad_hi[1] - pad_lo[1] < .04f && side_hi - side_lo < .04f :
            lenta ? pad_n > 100 && pad_hi[1] - pad_lo[1] > .19f && pad_hi[1] - pad_lo[1] < .32f && pad_hi[1] > -.37f && side_hi - side_lo < .04f :
            solta ? pad_n > 100 && pad_hi[1] - pad_lo[1] > .27f && pad_hi[1] - pad_lo[1] < .32f && side_hi - side_lo < .04f : pad_n > 100 && pad_hi[0] - pad_lo[0] > .17f && pad_hi[1] - pad_lo[1] > .27f && pad_hi[1] - pad_lo[1] < .32f && side_hi - side_lo < .02f;
        printf("%s: %u pad reads; both hands: height %.3f to %.3f m; one hand: %.3f to %.3f m; sideways %.3f m; at the end %.3f\n", certo ? "JOGO" : "ERRO", pad_n, pad_lo[0], pad_hi[0], pad_lo[1], pad_hi[1], side_hi - side_lo, pad_end);
        if (!certo) ruim++;
    }
    fflush(stdout); _exit(ruim != 0 || !s_voltas || (s_com_chip && !s_chip_quadros));
}
