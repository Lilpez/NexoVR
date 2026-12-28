/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * O app: abre o OpenXR (GLES), liga as portas do PS5 e desenha a cada quadro do Quest.
 * NativeActivity + android_native_app_glue (do NDK, Apache-2.0; ver CREDITOS.md). */
#include "comum.h"
#include "nexo.h"
#include "aparelho.h"
#include "atualizar.h"

#include <android/configuration.h>

#include <jni.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <android_native_app_glue.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/system_properties.h>

#define XR_USE_PLATFORM_ANDROID
#define XR_USE_GRAPHICS_API_OPENGL_ES
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>

/* desenho.c */
extern int g_saida_srgb;
int desenho_iniciar(void);
void desenho_novo_quadro(double agora, const float cabeca[4]);
int desenho_tem_video(double agora);
int desenho_chegou(double agora);
void desenho_imagem(int olho, const float p[16], const float v[9], const float agora[4]);
void desenho_placa_texto(const char *const *linhas, int n);
void desenho_placa(const float p[16], const float v[16]);
/* entrada.c */
int entrada_criar(XrInstance in, XrSession se);
void entrada_hands_start(XrInstance in, XrSystemId sis, XrSession se, int has_source);
void entrada_nova_sessao(void);
void entrada_recentrar(void);
int entrada_maos_contagem(int m);
void entrada_quadro(XrSession se, XrSpace chao, XrTime xt, const XrPosef *cabeca, int posicao, float olhos, int foco);
void entrada_visao(const XrFovf fov[2]);
void entrada_vibrar(XrSession se);
int entrada_mira(int m, float p[3], float q[4], float *gat);
int entrada_botao_menu(void);
/* menu.c */
extern float g_stat[4];
void menu_iniciar(JavaVM *vm, const char *lingua_quest, int passthrough);
int menu_pronto(void), menu_visivel(void), menu_quarto(void), menu_queda(void), menu_animando(void);
int desenho_mudando(void);
float entrada_segura(void);
void hud_desenhar(const float p[16], const float v[16], const float cab_pos[3], const float cab_q[4]);
int desenho_congelar(int sim);
void menu_quadro(const float cab_pos[3], const float cab_q[4], const float mira_p[2][3], const float mira_q[2][4],
                 const int mira_ok[2], const float gat[2], int botao_menu, int vivo, int ps5, const char *ip, const char *ip5);
void menu_desenhar(const float p[16], const float v[16], const float olho[3]);

/* largura x altura por olho. A 2016 a tela do app tinha menos pontos no centro (875 por unidade de tangente) do que
 * o visor mostra (~1146). O Quest 2 nao segura 2880 (GPU a 90%, 52..72 de 120 por s): comeca em 2304 e so sobe
 * se sobrar folga. O Quest 3 e o 3S tem uma GPU com cerca do dobro da forca: comecam no maior. O que se achou fica guardado. */
/* a lista (OLHO) e as regras de cada modelo estao em aparelho.h */

static struct {
    EGLDisplay dpy;
    EGLConfig cfg;
    EGLContext ctx;
    EGLSurface sup;
    XrInstance in;
    XrSystemId sis;
    XrSession se;
    XrSpace chao, cabeca;
    XrSessionState estado;
    int rodando, foco, sair, tem_hz, tem_chao_ext;
    XrSwapchain troca[2];
    uint32_t n_img[2];
    GLuint fb[2][8];
    int w, h;
    int degrau, max_w, max_h;       /* qual tamanho de OLHO esta em uso */
    int64_t fmt;
    int tem_fov;                    /* XR_FB_foveation: a GPU economiza na borda, onde o video ja tem menos pontos */
    XrFoveationProfileFB fov_perfil;
    PFN_xrUpdateSwapchainFB por_fov;
    int tem_tempo;                  /* GL_EXT_disjoint_timer_query: quanto a GPU leva por quadro */
    GLuint tempo[4];
    unsigned i_tempo;
    double gpu_soma;
    int gpu_n, repetidos;
    int tem_forca, trocou;          /* trocou: as imagens antigas sumiram, a proxima tem de ser desenhada */
    float hz[16];
    uint32_t n_hz;
    PFN_xrRequestDisplayRefreshRateFB pedir_hz;
    PFN_xrGetDisplayRefreshRateFB ler_hz;
    int tem_pass;                   /* XR_FB_passthrough: o "Seu quarto" do Ambiente */
    XrPassthroughFB pass;
    XrPassthroughLayerFB pass_camada;
    PFN_xrPassthroughStartFB pass_ligar;
    PFN_xrPassthroughPauseFB pass_parar;
    PFN_xrPassthroughLayerResumeFB camada_ligar;
    PFN_xrPassthroughLayerPauseFB camada_parar;
    int pass_ligado;
} X;

info_t g_info;
modelo_t g_modelo = {.nome = "Quest 2"};
_Atomic int g_bateria = -1;     /* 0..100; +1000 = carregando; -1 = nao sei */

static void ver_modelo(void)
{
    char m[PROP_VALUE_MAX] = {0}, d[PROP_VALUE_MAX] = {0};
    if (__system_property_get("ro.product.model", m) > 0) snprintf(g_modelo.nome, sizeof g_modelo.nome, "%s", m);
    __system_property_get("ro.product.device", d);
    g_modelo.tipo = ap_tipo(m, d);
    g_modelo.forte = g_modelo.tipo == AP_FORTE;         /* Quest 3 e Quest 3S */
    if (g_modelo.tipo == AP_FRACO) {
        /* Quest 1: o chip dele abre ate 4K a 60; o do PS5 manda 4K a 60 e 3200x1792 a 90, no limite. A compressao por programa
         * manda menos pontos (ate 3200x1824 a 60, 2688x1536 a 90). Sao so os valores de partida: o que a pessoa mudar fica. */
        g_aj.programa = 1;
        g_aj.p.nitidez = 0;
        LOGI("aparelho: modo leve do Quest 1");
    }
    LOGI("aparelho: %s%s", g_modelo.nome, g_modelo.forte ? " (resolucao de Quest 3 liberada)" : "");
}
static int melhor_degrau(void) { return ap_melhor(g_modelo.tipo); }
static int degrau_inicial(void) { return ap_degrau(g_modelo.tipo, g_aj.res, g_aj.nivel); }
/* a camera do Quest so roda enquanto "Seu quarto" esta na tela: ligada o tempo todo, gastava GPU no meio do jogo */
static void camera(int liga)
{
    if (!X.tem_pass || liga == X.pass_ligado) return;
    X.pass_ligado = liga;
    if (liga) { X.pass_ligar(X.pass); X.camada_ligar(X.pass_camada); }
    else { X.camada_parar(X.pass_camada); X.pass_parar(X.pass); }
    LOGI("camera do quarto: %s", liga ? "ligada" : "parada");
}

static int confere(XrResult r, const char *o)
{
    if (XR_SUCCEEDED(r)) return 1;
    char t[XR_MAX_RESULT_STRING_SIZE] = "?";
    if (X.in) xrResultToString(X.in, r, t);
    LOGW("OpenXR: %s falhou: %s (%d)", o, t, r);
    return 0;
}

/* -- EGL: um contexto GLES 3 sem janela (o OpenXR da as imagens) -------------------- */
static int egl_iniciar(void)
{
    X.dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!eglInitialize(X.dpy, NULL, NULL)) return -1;
    const EGLint att[] = {EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
                          EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_NONE};
    EGLint n = 0;
    if (!eglChooseConfig(X.dpy, att, &X.cfg, 1, &n) || n < 1) return -1;
    const EGLint ca[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    X.ctx = eglCreateContext(X.dpy, X.cfg, EGL_NO_CONTEXT, ca);
    const EGLint pa[] = {EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE};
    X.sup = eglCreatePbufferSurface(X.dpy, X.cfg, pa);
    if (X.ctx == EGL_NO_CONTEXT || X.sup == EGL_NO_SURFACE || !eglMakeCurrent(X.dpy, X.sup, X.sup, X.ctx)) return -1;
    LOGI("GL: %s / %s", glGetString(GL_RENDERER), glGetString(GL_VERSION));
    return 0;
}

/* -- OpenXR ------------------------------------------------------------------------- */
static int tem_extensao(const XrExtensionProperties *l, uint32_t n, const char *nome)
{
    for (uint32_t i = 0; i < n; i++)
        if (!strcmp(l[i].extensionName, nome)) return 1;
    return 0;
}

static void trocas_apagar(void)
{
    glFinish();
    for (int o = 0; o < 2; o++) {
        if (X.n_img[o]) glDeleteFramebuffers((GLsizei)X.n_img[o], X.fb[o]);
        X.n_img[o] = 0;
        if (X.troca[o] != XR_NULL_HANDLE) xrDestroySwapchain(X.troca[o]);
        X.troca[o] = XR_NULL_HANDLE;
    }
}

/* as imagens dos dois olhos no tamanho do degrau */
static int trocas_criar(int degrau)
{
    X.w = OLHO[degrau][0] < X.max_w ? OLHO[degrau][0] : X.max_w;
    X.h = OLHO[degrau][1] < X.max_h ? OLHO[degrau][1] : X.max_h;
    for (int o = 0; o < 2; o++) {
        XrSwapchainCreateInfoFoveationFB fi = {.type = XR_TYPE_SWAPCHAIN_CREATE_INFO_FOVEATION_FB, .flags = XR_SWAPCHAIN_CREATE_FOVEATION_SCALED_BIN_BIT_FB};
        XrSwapchainCreateInfo ti = {.type = XR_TYPE_SWAPCHAIN_CREATE_INFO, .next = X.tem_fov ? &fi : NULL,
                                    .usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT,
                                    .format = X.fmt, .sampleCount = 1, .width = (uint32_t)X.w, .height = (uint32_t)X.h,
                                    .faceCount = 1, .arraySize = 1, .mipCount = 1};
        if (!confere(xrCreateSwapchain(X.se, &ti, &X.troca[o]), "criar imagens")) return -1;
        XrSwapchainImageOpenGLESKHR im[8];
        for (int i = 0; i < 8; i++) im[i] = (XrSwapchainImageOpenGLESKHR){.type = XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR};
        uint32_t n = 0;
        if (!confere(xrEnumerateSwapchainImages(X.troca[o], 8, &n, (XrSwapchainImageBaseHeader *)im), "listar imagens") || n > 8) return -1;
        X.n_img[o] = n;
        glGenFramebuffers((GLsizei)n, X.fb[o]);
        for (uint32_t i = 0; i < n; i++) {
            glBindFramebuffer(GL_FRAMEBUFFER, X.fb[o][i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, im[i].image, 0);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (X.tem_fov) {
            const XrSwapchainStateFoveationFB ef = {.type = XR_TYPE_SWAPCHAIN_STATE_FOVEATION_FB, .profile = X.fov_perfil};
            confere(X.por_fov(X.troca[o], (const XrSwapchainStateBaseHeaderFB *)&ef), "economia na borda");
        }
    }
    X.degrau = degrau;
    LOGI("OpenXR: desenhando %dx%d por olho; economia na borda %s", X.w, X.h, X.tem_fov ? "sim" : "nao");
    return 0;
}

/* deste degrau para baixo, o primeiro que abrir */
static int trocas_menor(int degrau)
{
    for (; degrau <= ap_pior(g_modelo.tipo); degrau++) {
        trocas_apagar();
        if (trocas_criar(degrau) == 0) return 0;
    }
    return -1;
}

static float hz_agora(void);
static void mudar_degrau(int d)
{
    if (trocas_menor(d) != 0) X.sair = 1;
    X.trocou = 1;
}
/* a cada relato (5 s): 20 s seguidos com a GPU folgada e a tela lisa = um degrau acima, se ainda nao falhou nele */
static void talvez_subir(double ms_gpu, double batida, double tela, double hz)
{
    static int boas;
    const int pode = !g_aj.res && X.degrau > melhor_degrau() && X.degrau > g_aj.teto - 1;
    boas = pode && ms_gpu > 0 && batida > 0 && ms_gpu < 0.42 * batida && hz > 0 && tela > 0.98 * hz ? boas + 1 : 0;
    if (boas < 4) return;
    boas = 0;
    LOGI("tela: GPU com folga (%.1f de %.1f ms); sobe um degrau", ms_gpu, batida);
    mudar_degrau(X.degrau - 1);
    g_aj.nivel = X.degrau + 1;
    ajustes_gravar();
}

/* So chamada entre quadros, com a imagem do jogo na tela. Os primeiros 15 s nao contam: o Quest leva ~10 s para acelerar a GPU
 * (305 -> 525 MHz). Trechos de 2 s; tres seguidos abaixo de 93% da taxa da tela, sem troca
 * de taxa no meio: a GPU nao da conta deste tamanho, desce um degrau. Imagem lisa vale mais que os pontos a mais. */
static void vigiar_gpu(double agora, int vivo)
{
    static double de, inicio;
    static int n, ruins;
    static float hz0;
    static int res = -1;
    if (res != g_aj.res) {          /* a pessoa escolheu outro tamanho no menu */
        const int d = degrau_inicial();
        if (res >= 0 && d != X.degrau) mudar_degrau(d);
        res = g_aj.res;
        inicio = agora;
        de = 0;
    }
    const int joga = vivo && X.foco && !menu_visivel();
    if (!joga) inicio = agora;
    const int vale = joga && agora - inicio > 15000;
    if (vale && de) n++;
    if (de && vale && agora - de < 2000) return;
    const float hz = hz_agora();
    if (de && vale && hz > 0 && hz == hz0) {
        const double fps = n * 1000.0 / (agora - de);
        ruins = fps < 0.93 * (double)hz ? ruins + 1 : 0;
        if (ruins >= 3 && !g_aj.res && X.degrau < ap_pior(g_modelo.tipo)) {
            LOGW("tela: %.1f de %.0f por s a %dx%d; desce um degrau", fps, (double)hz, X.w, X.h);
            mudar_degrau(X.degrau + 1);
            g_aj.nivel = g_aj.teto = X.degrau + 1;
            ajustes_gravar();
            ruins = 0;
            hz0 = 0;            /* o trecho seguinte pega o tranco da troca: nao conta */
            n = 0;
            de = 0;
            inicio = agora_ms() - 10000;   /* 5 s de descanso */
            return;
        }
    } else
        ruins = 0;
    hz0 = vale ? hz : 0;
    de = vale ? agora : 0;
    n = 0;
}

static void gpu_ler(unsigned i)
{
    GLuint ok = 0, ns = 0;
    glGetQueryObjectuiv(X.tempo[i], GL_QUERY_RESULT_AVAILABLE, &ok);
    if (!ok) return;
    glGetQueryObjectuiv(X.tempo[i], GL_QUERY_RESULT, &ns);
    X.gpu_soma += ns / 1e6;
    X.gpu_n++;
}

static int xr_iniciar(struct android_app *app)
{
    PFN_xrInitializeLoaderKHR iniciar = NULL;
    xrGetInstanceProcAddr(XR_NULL_HANDLE, "xrInitializeLoaderKHR", (PFN_xrVoidFunction *)&iniciar);
    if (!iniciar) return -1;
    XrLoaderInitInfoAndroidKHR li = {.type = XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR, .applicationVM = app->activity->vm,
                                     .applicationContext = app->activity->clazz};
    if (!confere(iniciar((const XrLoaderInitInfoBaseHeaderKHR *)&li), "iniciar o carregador")) return -1;

    uint32_t n = 0;
    xrEnumerateInstanceExtensionProperties(NULL, 0, &n, NULL);
    XrExtensionProperties *ex = calloc(n ? n : 1, sizeof *ex);
    for (uint32_t i = 0; i < n; i++) ex[i].type = XR_TYPE_EXTENSION_PROPERTIES;
    xrEnumerateInstanceExtensionProperties(NULL, n, &n, ex);
    const char *pedidas[11];
    uint32_t np = 0;
    pedidas[np++] = XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME;
    pedidas[np++] = XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME;
    if ((X.tem_hz = tem_extensao(ex, n, XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME))) pedidas[np++] = XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME;
    if ((X.tem_chao_ext = tem_extensao(ex, n, XR_EXT_LOCAL_FLOOR_EXTENSION_NAME))) pedidas[np++] = XR_EXT_LOCAL_FLOOR_EXTENSION_NAME;
    if ((X.tem_pass = tem_extensao(ex, n, XR_FB_PASSTHROUGH_EXTENSION_NAME))) pedidas[np++] = XR_FB_PASSTHROUGH_EXTENSION_NAME;
    if ((X.tem_fov = tem_extensao(ex, n, XR_FB_SWAPCHAIN_UPDATE_STATE_EXTENSION_NAME) && tem_extensao(ex, n, XR_FB_FOVEATION_EXTENSION_NAME) &&
                     tem_extensao(ex, n, XR_FB_FOVEATION_CONFIGURATION_EXTENSION_NAME))) {
        pedidas[np++] = XR_FB_SWAPCHAIN_UPDATE_STATE_EXTENSION_NAME;
        pedidas[np++] = XR_FB_FOVEATION_EXTENSION_NAME;
        pedidas[np++] = XR_FB_FOVEATION_CONFIGURATION_EXTENSION_NAME;
    }
    X.tem_forca = tem_extensao(ex, n, XR_EXT_PERFORMANCE_SETTINGS_EXTENSION_NAME);
    if (X.tem_forca) pedidas[np++] = XR_EXT_PERFORMANCE_SETTINGS_EXTENSION_NAME;
    const int hands = tem_extensao(ex, n, XR_EXT_HAND_TRACKING_EXTENSION_NAME);
    const int hands_source = hands && tem_extensao(ex, n, XR_EXT_HAND_TRACKING_DATA_SOURCE_EXTENSION_NAME);
    if (hands) pedidas[np++] = XR_EXT_HAND_TRACKING_EXTENSION_NAME;
    if (hands_source) pedidas[np++] = XR_EXT_HAND_TRACKING_DATA_SOURCE_EXTENSION_NAME;
    const int tem_gles = tem_extensao(ex, n, XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME);
    free(ex);
    if (!tem_gles) {
        LOGW("OpenXR: sem GLES");
        return -1;
    }
    XrInstanceCreateInfoAndroidKHR ia = {.type = XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR, .applicationVM = app->activity->vm,
                                         .applicationActivity = app->activity->clazz};
    XrInstanceCreateInfo ci = {.type = XR_TYPE_INSTANCE_CREATE_INFO, .next = &ia, .enabledExtensionCount = np,
                               .enabledExtensionNames = pedidas};
    snprintf(ci.applicationInfo.applicationName, sizeof ci.applicationInfo.applicationName, "NexoVR");
    ci.applicationInfo.applicationVersion = APP_CODIGO;
    snprintf(ci.applicationInfo.engineName, sizeof ci.applicationInfo.engineName, "NexoVR");
    ci.applicationInfo.apiVersion = XR_API_VERSION_1_0;
    if (!confere(xrCreateInstance(&ci, &X.in), "criar a instancia")) return -1;
    XrInstanceProperties ip = {.type = XR_TYPE_INSTANCE_PROPERTIES};
    xrGetInstanceProperties(X.in, &ip);
    LOGI("OpenXR: %s %u.%u.%u; taxa da tela %s, chao %s", ip.runtimeName, XR_VERSION_MAJOR(ip.runtimeVersion),
         XR_VERSION_MINOR(ip.runtimeVersion), XR_VERSION_PATCH(ip.runtimeVersion), X.tem_hz ? "sim" : "nao",
         X.tem_chao_ext ? "local_floor" : "sem extensao");

    XrSystemGetInfo sg = {.type = XR_TYPE_SYSTEM_GET_INFO, .formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY};
    if (!confere(xrGetSystem(X.in, &sg, &X.sis), "achar o oculos")) return -1;
    PFN_xrGetOpenGLESGraphicsRequirementsKHR req = NULL;
    xrGetInstanceProcAddr(X.in, "xrGetOpenGLESGraphicsRequirementsKHR", (PFN_xrVoidFunction *)&req);
    XrGraphicsRequirementsOpenGLESKHR gr = {.type = XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR};
    if (!req || !confere(req(X.in, X.sis, &gr), "requisitos do GLES")) return -1;

    if (egl_iniciar() != 0) {
        LOGW("EGL nao abriu");
        return -1;
    }
    XrGraphicsBindingOpenGLESAndroidKHR gb = {.type = XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR, .display = X.dpy,
                                              .config = X.cfg, .context = X.ctx};
    XrSessionCreateInfo sc = {.type = XR_TYPE_SESSION_CREATE_INFO, .next = &gb, .systemId = X.sis};
    if (!confere(xrCreateSession(X.in, &sc, &X.se), "criar a sessao")) return -1;

    /* o espaco do chao, como o 'local-floor' da pagina */
    XrReferenceSpaceCreateInfo rc = {.type = XR_TYPE_REFERENCE_SPACE_CREATE_INFO, .poseInReferenceSpace.orientation.w = 1};
    rc.referenceSpaceType = X.tem_chao_ext ? XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR_EXT : XR_REFERENCE_SPACE_TYPE_STAGE;
    if (xrCreateReferenceSpace(X.se, &rc, &X.chao) != XR_SUCCESS) {
        rc.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
        rc.poseInReferenceSpace.position.y = -1.6f;   /* sem chao: a cabeca comeca a 1,6 m */
        if (!confere(xrCreateReferenceSpace(X.se, &rc, &X.chao), "espaco do chao")) return -1;
        LOGW("OpenXR: sem espaco de chao, usando o local a 1,6 m");
    }
    XrReferenceSpaceCreateInfo vc = {.type = XR_TYPE_REFERENCE_SPACE_CREATE_INFO, .referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW,
                                     .poseInReferenceSpace.orientation.w = 1};
    if (!confere(xrCreateReferenceSpace(X.se, &vc, &X.cabeca), "espaco da cabeca")) return -1;

    /* as imagens de cada olho */
    XrViewConfigurationView vv[2] = {{.type = XR_TYPE_VIEW_CONFIGURATION_VIEW}, {.type = XR_TYPE_VIEW_CONFIGURATION_VIEW}};
    uint32_t nv = 0;
    if (!confere(xrEnumerateViewConfigurationViews(X.in, X.sis, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &nv, vv), "olhos") || nv != 2)
        return -1;
    X.max_w = (int)vv[0].maxImageRectWidth;
    X.max_h = (int)vv[0].maxImageRectHeight;
    LOGI("OpenXR: olho recomendado %ux%u, maximo %dx%d", vv[0].recommendedImageRectWidth, vv[0].recommendedImageRectHeight, X.max_w, X.max_h);
    uint32_t nf = 0;
    XrResult rf = xrEnumerateSwapchainFormats(X.se, 0, &nf, NULL);
    int64_t fmts[256];   /* o Quest oferece 71: com 64 a lista vinha vazia (XR_ERROR_SIZE_INSUFFICIENT) */
    if (nf > 256) nf = 256;
    if (nf) rf = xrEnumerateSwapchainFormats(X.se, nf, &nf, fmts);
    {   /* diz o que o Quest oferece: se nada casar, da para ver no log */
        char l[512] = {0};
        for (uint32_t i = 0; i < nf && strlen(l) < 480; i++) snprintf(l + strlen(l), sizeof l - strlen(l), " 0x%llx", (unsigned long long)fmts[i]);
        LOGI("OpenXR: %u formatos de imagem (resultado %d):%s", nf, (int)rf, l);
    }
    int64_t fmt = 0;
    for (uint32_t i = 0; i < nf; i++) if (fmts[i] == GL_SRGB8_ALPHA8) fmt = GL_SRGB8_ALPHA8;
    if (!fmt) {
        for (uint32_t i = 0; i < nf; i++) if (fmts[i] == GL_RGBA8) fmt = GL_RGBA8;
        g_saida_srgb = 0;
    }
    if (!fmt && nf) {                 /* nenhum dos dois conhecidos: usa o primeiro que ele oferece */
        fmt = fmts[0];
        g_saida_srgb = fmt == GL_SRGB8_ALPHA8;
    }
    if (!fmt && !nf) {                /* a lista veio vazia: o Quest sempre aceita sRGB */
        fmt = GL_SRGB8_ALPHA8;
        g_saida_srgb = 1;
    }
    if (!fmt) {
        LOGW("OpenXR: nenhum formato de imagem conhecido");
        return -1;
    }
    X.fmt = fmt;
    if (X.tem_fov) {
        PFN_xrCreateFoveationProfileFB criar = NULL;
        xrGetInstanceProcAddr(X.in, "xrCreateFoveationProfileFB", (PFN_xrVoidFunction *)&criar);
        xrGetInstanceProcAddr(X.in, "xrUpdateSwapchainFB", (PFN_xrVoidFunction *)&X.por_fov);
        /* fixa: a dinamica ficou em 0 com a GPU a 99% (medido) */
        XrFoveationLevelProfileCreateInfoFB nv2 = {.type = XR_TYPE_FOVEATION_LEVEL_PROFILE_CREATE_INFO_FB, .level = XR_FOVEATION_LEVEL_MEDIUM_FB,
                                                   .dynamic = XR_FOVEATION_DYNAMIC_DISABLED_FB};
        const XrFoveationProfileCreateInfoFB pf = {.type = XR_TYPE_FOVEATION_PROFILE_CREATE_INFO_FB, .next = &nv2};
        if (!criar || !X.por_fov || !confere(criar(X.se, &pf, &X.fov_perfil), "economia na borda")) X.tem_fov = 0;
    }
    if (trocas_menor(degrau_inicial()) != 0) return -1;
    const char *exts = (const char *)glGetString(GL_EXTENSIONS);
    if ((X.tem_tempo = exts && strstr(exts, "GL_EXT_disjoint_timer_query") != NULL)) glGenQueries(4, X.tempo);
    if (X.tem_hz) {
        xrGetInstanceProcAddr(X.in, "xrRequestDisplayRefreshRateFB", (PFN_xrVoidFunction *)&X.pedir_hz);
        xrGetInstanceProcAddr(X.in, "xrGetDisplayRefreshRateFB", (PFN_xrVoidFunction *)&X.ler_hz);
        PFN_xrEnumerateDisplayRefreshRatesFB lista = NULL;
        xrGetInstanceProcAddr(X.in, "xrEnumerateDisplayRefreshRatesFB", (PFN_xrVoidFunction *)&lista);
        if (!lista || lista(X.se, 16, &X.n_hz, X.hz) != XR_SUCCESS || X.n_hz > 16) X.n_hz = 0;
        char t[128] = {0};
        for (uint32_t i = 0; i < X.n_hz; i++) snprintf(t + strlen(t), sizeof t - strlen(t), "%.0f ", (double)X.hz[i]);
        LOGI("OpenXR: taxas da tela: %s", t);
    }
    entrada_criar(X.in, X.se);
    if (hands) entrada_hands_start(X.in, X.sis, X.se, hands_source);
    else LOGI("hands: this headset's OpenXR has no hand tracking");
    if (desenho_iniciar() != 0) LOGW("desenho: nao iniciou; so a placa");
    if (X.tem_pass) {   /* a camera do Quest atras do menu, quando a pessoa escolhe "Seu quarto" */
        PFN_xrCreatePassthroughFB criar = NULL;
        PFN_xrCreatePassthroughLayerFB camada = NULL;
        xrGetInstanceProcAddr(X.in, "xrCreatePassthroughFB", (PFN_xrVoidFunction *)&criar);
        xrGetInstanceProcAddr(X.in, "xrCreatePassthroughLayerFB", (PFN_xrVoidFunction *)&camada);
        XrPassthroughCreateInfoFB pc = {.type = XR_TYPE_PASSTHROUGH_CREATE_INFO_FB};
        XrPassthroughLayerCreateInfoFB lc = {.type = XR_TYPE_PASSTHROUGH_LAYER_CREATE_INFO_FB,
                                             .purpose = XR_PASSTHROUGH_LAYER_PURPOSE_RECONSTRUCTION_FB};
        xrGetInstanceProcAddr(X.in, "xrPassthroughStartFB", (PFN_xrVoidFunction *)&X.pass_ligar);
        xrGetInstanceProcAddr(X.in, "xrPassthroughPauseFB", (PFN_xrVoidFunction *)&X.pass_parar);
        xrGetInstanceProcAddr(X.in, "xrPassthroughLayerResumeFB", (PFN_xrVoidFunction *)&X.camada_ligar);
        xrGetInstanceProcAddr(X.in, "xrPassthroughLayerPauseFB", (PFN_xrVoidFunction *)&X.camada_parar);
        if (!X.pass_ligar || !X.pass_parar || !X.camada_ligar || !X.camada_parar || !criar || !camada || !confere(criar(X.se, &pc, &X.pass), "abrir a camera")) X.tem_pass = 0;
        else {
            lc.passthrough = X.pass;
            if (!confere(camada(X.se, &lc, &X.pass_camada), "camada da camera")) X.tem_pass = 0;
        }
    }
    {
        char l[4] = {0};
        AConfiguration_getLanguage(app->config, l);
        menu_iniciar(app->activity->vm, l, X.tem_pass);
        tela_atividade(app->activity->clazz);
    }
    return 0;
}

static float hz_agora(void)
{
    float h = 0;
    if (X.ler_hz) X.ler_hz(X.se, &h);
    return h;
}

static void pedir_hz(float quer, const char *por)
{
    if (!X.pedir_hz) return;
    int tem = 0;
    for (uint32_t i = 0; i < X.n_hz; i++) if (fabsf(X.hz[i] - quer) < 0.5f) tem = 1;
    if (!tem || fabsf(hz_agora() - quer) < 0.5f) return;
    const XrResult r = X.pedir_hz(X.se, quer);
    LOGI("tela do Quest -> %.0f Hz (%s): %s", (double)quer, por, XR_SUCCEEDED(r) ? "aceito" : "recusado");
}

static void eventos_xr(struct android_app *app)
{
    XrEventDataBuffer ev = {.type = XR_TYPE_EVENT_DATA_BUFFER};
    while (xrPollEvent(X.in, &ev) == XR_SUCCESS) {
        switch (ev.type) {
        case XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED: {
            const XrEventDataSessionStateChanged *e = (const XrEventDataSessionStateChanged *)&ev;
            X.estado = e->state;
            LOGI("OpenXR: estado %d", e->state);
            X.foco = e->state == XR_SESSION_STATE_FOCUSED;
            if (e->state == XR_SESSION_STATE_READY) {
                XrSessionBeginInfo bi = {.type = XR_TYPE_SESSION_BEGIN_INFO,
                                         .primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO};
                if (confere(xrBeginSession(X.se, &bi), "comecar a sessao")) {
                    X.rodando = 1;
                    entrada_nova_sessao();
                    if (X.tem_forca) {   /* sem pedir, a GPU ficou a 305 MHz com 97% de uso */
                        PFN_xrPerfSettingsSetPerformanceLevelEXT forca = NULL;
                        xrGetInstanceProcAddr(X.in, "xrPerfSettingsSetPerformanceLevelEXT", (PFN_xrVoidFunction *)&forca);
                        if (forca) confere(forca(X.se, XR_PERF_SETTINGS_DOMAIN_GPU_EXT, XR_PERF_SETTINGS_LEVEL_SUSTAINED_HIGH_EXT), "forca da GPU");
                    }
                    pedir_hz(g_modelo.tipo == AP_FRACO ? 72 : 90, "inicio");
                }
            } else if (e->state == XR_SESSION_STATE_STOPPING) {
                xrEndSession(X.se);
                X.rodando = 0;
            } else if (e->state == XR_SESSION_STATE_EXITING || e->state == XR_SESSION_STATE_LOSS_PENDING) {
                X.sair = 1;
                ANativeActivity_finish(app->activity);
            }
            break;
        }
        case XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING:
            LOGI("OpenXR: recentrado");
            entrada_recentrar();
            break;
        case XR_TYPE_EVENT_DATA_DISPLAY_REFRESH_RATE_CHANGED_FB: {
            const XrEventDataDisplayRefreshRateChangedFB *e = (const XrEventDataDisplayRefreshRateChangedFB *)&ev;
            LOGI("tela do Quest: %.0f -> %.0f Hz", (double)e->fromDisplayRefreshRate, (double)e->toDisplayRefreshRate);
            break;
        }
        case XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING:
            X.sair = 1;
            ANativeActivity_finish(app->activity);
            break;
        default:
            break;
        }
        ev = (XrEventDataBuffer){.type = XR_TYPE_EVENT_DATA_BUFFER};
    }
}

/* -- matrizes (por colunas, como o GL) ---------------------------------------------- */
static void projecao(const XrFovf *f, float m[16])
{
    const float l = tanf(f->angleLeft), r = tanf(f->angleRight), u = tanf(f->angleUp), d = tanf(f->angleDown);
    const float n = 0.05f, lon = 100.0f, w = r - l, h = u - d;
    memset(m, 0, 64);
    m[0] = 2 / w;
    m[5] = 2 / h;
    m[8] = (r + l) / w;
    m[9] = (u + d) / h;
    m[10] = -(lon + n) / (lon - n);
    m[11] = -1;
    m[14] = -2 * lon * n / (lon - n);
}

static void giro_matriz(const XrQuaternionf *q, float R[3][3])   /* R[linha][coluna] */
{
    const float x = q->x, y = q->y, z = q->z, w = q->w;
    R[0][0] = 1 - 2 * (y * y + z * z); R[0][1] = 2 * (x * y - z * w);     R[0][2] = 2 * (x * z + y * w);
    R[1][0] = 2 * (x * y + z * w);     R[1][1] = 1 - 2 * (x * x + z * z); R[1][2] = 2 * (y * z - x * w);
    R[2][0] = 2 * (x * z - y * w);     R[2][1] = 2 * (y * z + x * w);     R[2][2] = 1 - 2 * (x * x + y * y);
}

/* do mundo para o olho: so o giro (3x3), e completa (4x4) */
static void vista3(const XrPosef *p, float v[9])
{
    float R[3][3];
    giro_matriz(&p->orientation, R);
    for (int c = 0; c < 3; c++)
        for (int l = 0; l < 3; l++) v[c * 3 + l] = R[c][l];   /* transposta */
}
static void vista4(const XrPosef *p, float v[16])
{
    float R[3][3];
    giro_matriz(&p->orientation, R);
    const float t[3] = {p->position.x, p->position.y, p->position.z};
    memset(v, 0, 64);
    for (int c = 0; c < 3; c++)
        for (int l = 0; l < 3; l++) v[c * 4 + l] = R[c][l];
    for (int l = 0; l < 3; l++) v[12 + l] = -(R[0][l] * t[0] + R[1][l] * t[1] + R[2][l] * t[2]);
    v[15] = 1;
}

/* -- relato de 5 s, como a pagina --------------------------------------------------- */
static void relatar(double s, int quadros_xr)
{
    pthread_mutex_lock(&g_med.trava);
    const float dm = meio(&g_med.dec), dp = pior(&g_med.dec), am = meio(&g_med.atraso), ap = pior(&g_med.atraso);
    const int nc = g_med.corr.n;
    const float cm = meio(&g_med.corr), cp = pior(&g_med.corr);
    g_med.dec.n = g_med.atraso.n = g_med.corr.n = 0;
    pthread_mutex_unlock(&g_med.trava);
    amostras_t r = {.n = 0};
    pthread_mutex_lock(&g_ps5.trava);
    for (int i = 0; i < g_ps5.n_rtts; i++) amostra(&r, g_ps5.rtts[i]);
    pthread_mutex_unlock(&g_ps5.trava);
    const int rec = atomic_exchange(&g_med.recebidos, 0), sai = atomic_exchange(&g_med.saidas, 0);
    const int mos = atomic_exchange(&g_med.mostrados, 0), pul = atomic_exchange(&g_med.pulados, 0);
    const int sem = atomic_exchange(&g_med.sem_codigo, 0), vib = atomic_exchange(&g_med.vibrou, 0);
    const int pcm = atomic_exchange(&g_med.pcm, 0);
    const int m0 = entrada_maos_contagem(0), m1 = entrada_maos_contagem(1);
    const double fs = s > 0 ? s : 1;
    char corr[96] = "";
    if (nc) snprintf(corr, sizeof corr, "; correcao do giro %.1f graus (pior %.1f)", (double)cm, (double)cp);
    LOGI("oculos %.1f por s (%.0f Hz); ida e volta %.1f ms; video %.1f chegam, %.1f mostrados por s; abrir %.1f ms (pior %.1f); "
         "da cabeca ao desenho %.1f ms (pior %.1f); descartados %d; pulados %d; sem codigo %d; controles %.1f e %.1f por s, "
         "vibracoes %d; som %.1f pacotes por s%s",
         quadros_xr / fs, (double)hz_agora(), (double)meio(&r), rec / fs, mos / fs, (double)dm, (double)dp, (double)am, (double)ap,
         sai - mos > 0 ? sai - mos : 0, pul, sem, m0 / fs, m1 / fs, vib, pcm / fs, corr);
    {   /* onde se perdem os quadros: decodificados -> chegaram ao leitor -> pegos */
        extern _Atomic uint32_t g_prontos;
        extern int g_falhou, g_falha_cod;
        static uint32_t prontos0;
        const uint32_t p = atomic_load(&g_prontos);
        LOGI("quedas: decodificados %d, no leitor %u, mostrados %d; leitor recusou %d (codigo %d)", sai, p - prontos0, mos, g_falhou, g_falha_cod);
        prontos0 = p;
        g_falhou = 0;
    }
    LOGI("tela: %dx%d por olho, GPU %.1f ms por desenho, %.1f reaproveitados por s (batida %.1f ms)", X.w, X.h, X.gpu_n ? X.gpu_soma / X.gpu_n : 0.0, X.repetidos / fs,
         hz_agora() > 0 ? 1000.0 / (double)hz_agora() : 0.0);
    const double gpu = X.gpu_n ? X.gpu_soma / X.gpu_n : 0;
    X.gpu_soma = 0;
    X.gpu_n = X.repetidos = 0;
    g_info = (info_t){.chegam = (float)(rec / fs), .abrir = dm == dm ? dm : 0, .gpu = (float)gpu, .tela = (float)(quadros_xr / fs), .w = X.w, .h = X.h,
                      .mbps = (float)(atomic_exchange(&g_med.bytes, 0) * 8.0 / 1e6 / fs), .pior = ap == ap ? ap : 0};
    if (desenho_tem_video(agora_ms()) && !menu_visivel()) talvez_subir(gpu, rec ? 1000.0 * fs / rec : 0, quadros_xr / fs, (double)hz_agora());
    video_folga(dm == dm ? (double)dm : 0, rec / fs);
    /* a tela no multiplo do jogo: 90 quadros -> 90 Hz (um por desenho); 60 -> 120 Hz (cada um duas vezes) */
    g_stat[0] = (float)(mos / fs);
    g_stat[1] = am == am ? am : 0;
    g_stat[2] = meio(&r) == meio(&r) ? meio(&r) : 0;
    g_stat[3] = hz_agora();
    const double qps = rec / fs;
    int tem60 = 0;
    for (uint32_t i = 0; i < X.n_hz; i++) tem60 |= fabsf(X.hz[i] - 60.0f) < 0.5f;
    float quer = ap_hz(g_modelo.tipo, qps, tem60);
    if (g_aj.hz) quer = (float)g_aj.hz;   /* escolhido no menu */
    if (quer > 0) {
        char por[64];
        snprintf(por, sizeof por, "o jogo manda %.1f quadros/s", qps);
        pedir_hz(quer, por);
    }
}

/* -- um quadro do Quest ---------------------------------------------------------------- */
static void quadro(void)
{
    vigiar_gpu(agora_ms(), desenho_tem_video(agora_ms()));   /* antes de comecar: aqui nenhuma imagem esta pega */
    XrFrameWaitInfo wi = {.type = XR_TYPE_FRAME_WAIT_INFO};
    XrFrameState fs = {.type = XR_TYPE_FRAME_STATE};
    if (!confere(xrWaitFrame(X.se, &wi, &fs), "esperar o quadro")) return;
    XrFrameBeginInfo bi = {.type = XR_TYPE_FRAME_BEGIN_INFO};
    if (!confere(xrBeginFrame(X.se, &bi), "comecar o quadro")) return;
    const double agora = agora_ms();
    static double visao, escrito, relato;
    static int quadros_xr, vivo_antes = -1, ps5_antes = -1;
    if (!relato) relato = agora;
    quadros_xr++;

    XrView vw[2] = {{.type = XR_TYPE_VIEW}, {.type = XR_TYPE_VIEW}}, vc[2] = {{.type = XR_TYPE_VIEW}, {.type = XR_TYPE_VIEW}};
    XrViewState vs = {.type = XR_TYPE_VIEW_STATE}, vsc = {.type = XR_TYPE_VIEW_STATE};
    uint32_t n = 0;
    XrViewLocateInfo li = {.type = XR_TYPE_VIEW_LOCATE_INFO, .viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,
                           .displayTime = fs.predictedDisplayTime, .space = X.chao};
    const int olhos_ok = xrLocateViews(X.se, &li, &vs, 2, &n, vw) == XR_SUCCESS && n == 2 &&
                         (vs.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT);
    li.space = X.cabeca;
    const int olhos_cab = xrLocateViews(X.se, &li, &vsc, 2, &n, vc) == XR_SUCCESS && n == 2;
    XrSpaceLocation cab = {.type = XR_TYPE_SPACE_LOCATION};
    const int cab_ok = xrLocateSpace(X.cabeca, X.chao, fs.predictedDisplayTime, &cab) == XR_SUCCESS &&
                       (cab.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT);
    float cabeca_q[4] = {0, 0, 0, 1};
    if (cab_ok) {
        float olhos = 0.063f;
        if (olhos_ok) {
            const float dx = vw[0].pose.position.x - vw[1].pose.position.x, dy = vw[0].pose.position.y - vw[1].pose.position.y,
                        dz = vw[0].pose.position.z - vw[1].pose.position.z;
            olhos = sqrtf(dx * dx + dy * dy + dz * dz);
            if (!(olhos >= 0.04f && olhos <= 0.09f)) olhos = 0.063f;
        }
        entrada_quadro(X.se, X.chao, fs.predictedDisplayTime, &cab.pose,
                       (cab.locationFlags & XR_SPACE_LOCATION_POSITION_TRACKED_BIT) != 0, olhos, X.foco);
        memcpy(cabeca_q, &cab.pose.orientation, 16);
    }
    if (olhos_ok && agora - visao > 1000) {
        visao = agora;
        const XrFovf f[2] = {vw[0].fov, vw[1].fov};
        entrada_visao(f);
    }
    entrada_vibrar(X.se);
    desenho_novo_quadro(agora, cabeca_q);
    const int botao_menu = entrada_botao_menu();

    pthread_mutex_lock(&g_ps5.trava);
    const int ps5 = agora - g_ps5.eco_ms < 1000 && g_ps5.n_rtts;
    pthread_mutex_unlock(&g_ps5.trava);
    const int vivo = desenho_tem_video(agora);
    if (menu_pronto() && cab_ok) {
        float mp[2][3], mq[2][4], gat[2];
        int mok[2];
        for (int m = 0; m < 2; m++) mok[m] = entrada_mira(m, mp[m], mq[m], &gat[m]);
        char ips[96], ip5[INET_ADDRSTRLEN];
        rede_meus_ips(ips, sizeof ips);
        const uint32_t p5 = rede_ip_ps5();
        inet_ntop(AF_INET, &p5, ip5, sizeof ip5);
        if (!p5) snprintf(ip5, sizeof ip5, "-");
        if (p5 == htonl(INADDR_LOOPBACK)) snprintf(ip5, sizeof ip5, "USB");
        const float cp[3] = {cab.pose.position.x, cab.pose.position.y, cab.pose.position.z};
        menu_quadro(cp, cabeca_q, (const float(*)[3])mp, (const float(*)[4])mq, mok, gat, botao_menu, vivo, ps5, ips, ip5);
    }
    const int quarto = X.tem_pass && menu_quarto();
    camera(quarto);
    const int parada = desenho_congelar(!vivo && menu_queda()) && !vivo && menu_queda();
    if (vivo != vivo_antes || ps5 != ps5_antes) {
        LOGI("estado: PS5 %s, imagem %s", ps5 ? "responde" : "calado", vivo ? "chegando" : "parada");
        vivo_antes = vivo;
        ps5_antes = ps5;
        escrito = 0;
    }
    if (agora - escrito > 500) {   /* a placa: so quando nao ha imagem ou o PS5 nao responde */
        escrito = agora;
        char ips[96], meu[112], dele[48], ip5[INET_ADDRSTRLEN];
        const int rede = rede_meus_ips(ips, sizeof ips);
        const uint32_t p5 = rede_ip_ps5();
        inet_ntop(AF_INET, &p5, ip5, sizeof ip5);
        snprintf(meu, sizeof meu, "QUEST %s", ips);
        snprintf(dele, sizeof dele, "PS5 %s", ip5);
        const char *l[4];
        int nl = 0;
        if (!rede && !ps5) { l[nl++] = "NO NETWORK"; l[nl++] = "TURN ON THE QUEST WI-FI"; }
        else if (!ps5) { l[nl++] = "WAITING FOR THE PS5"; l[nl++] = rede_ps5_ligado() ? "PS5 FOUND, NO ANSWER" : "START NEXOVR ON THE PS5"; l[nl++] = meu; l[nl++] = dele; }
        else { l[nl++] = "CONNECTED TO THE PS5"; l[nl++] = vivo ? "" : video_erro(); l[nl++] = meu; }
        desenho_placa_texto(l, nl);
    }

    static XrCompositionLayerProjectionView pv[2];
    static int repete;       /* quantas vezes seguidas a mesma imagem pode voltar; 0 = desenhar */
    XrCompositionLayerProjection camada = {.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION, .space = X.chao, .viewCount = 2, .views = pv};
    XrCompositionLayerPassthroughFB cam = {.type = XR_TYPE_COMPOSITION_LAYER_PASSTHROUGH_FB, .layerHandle = X.pass_camada};
    const XrCompositionLayerBaseHeader *camadas[2] = {(const XrCompositionLayerBaseHeader *)&camada, NULL};
    if (quarto) {
        camada.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
        camadas[0] = (const XrCompositionLayerBaseHeader *)&cam;
        camadas[1] = (const XrCompositionLayerBaseHeader *)&camada;
    }
    int desenhou = 0;
    /* A mesma imagem do jogo (jogo a 60, tela a 120): entrega de novo o que ja foi desenhado, com a pose de quando foi, e o
     * proprio Quest acerta o giro da cabeca. Redesenhar dava a mesma imagem e dobrava o trabalho da GPU. */
    if (X.trocou) repete = X.trocou = 0;
    const int so_jogo = vivo && !quarto;
    if (desenho_mudando() || menu_animando()) repete = 0;   /* algo se move na tela: um desenho por batida */
    if (fs.shouldRender && olhos_ok && so_jogo && repete > 0 && (menu_visivel() || !desenho_chegou(agora))) {
        repete--;
        X.repetidos++;
        desenhou = 2;
    } else if (fs.shouldRender && olhos_ok) {
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        const unsigned it = X.i_tempo++ & 3u;
        if (X.tem_tempo) {
            if (X.i_tempo > 4) gpu_ler(it);
            glBeginQuery(0x88BF, X.tempo[it]);   /* GL_TIME_ELAPSED_EXT */
        }
        for (int o = 0; o < 2; o++) {
            uint32_t idx = 0;
            XrSwapchainImageAcquireInfo ai = {.type = XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
            XrSwapchainImageWaitInfo wti = {.type = XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO, .timeout = XR_INFINITE_DURATION};
            if (!confere(xrAcquireSwapchainImage(X.troca[o], &ai, &idx), "pegar imagem")) break;
            xrWaitSwapchainImage(X.troca[o], &wti);
            glBindFramebuffer(GL_FRAMEBUFFER, X.fb[o][idx]);
            glViewport(0, 0, X.w, X.h);
            if (quarto) glClearColor(0, 0, 0, 0);                       /* a camera aparece por tras */
            else if (menu_visivel() && !vivo) glClearColor(0.0033f, 0.0040f, 0.0060f, 1);   /* fundo escuro da marca (linear) */
            else glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            float p[16];
            projecao(&vw[o].fov, p);
            if (vivo || parada) {
                float v[9];
                vista3(&vw[o].pose, v);
                const float q[4] = {vw[o].pose.orientation.x, vw[o].pose.orientation.y, vw[o].pose.orientation.z, vw[o].pose.orientation.w};
                desenho_imagem(o, p, v, q);
            }
            if (menu_visivel()) {
                float v[16];
                vista4(&vw[o].pose, v);
                const float olho[3] = {vw[o].pose.position.x, vw[o].pose.position.y, vw[o].pose.position.z};
                menu_desenhar(p, v, olho);
            } else if (!menu_pronto() && (!vivo || !ps5) && olhos_cab) {
                float v[16], pc[16];
                vista4(&vc[o].pose, v);
                projecao(&vc[o].fov, pc);
                desenho_placa(pc, v);
            }
            if (cab_ok) {
                float v[16];
                vista4(&vw[o].pose, v);
                const float cp[3] = {cab.pose.position.x, cab.pose.position.y, cab.pose.position.z};
                hud_desenhar(p, v, cp, cabeca_q);
            }
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            XrSwapchainImageReleaseInfo ri = {.type = XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
            xrReleaseSwapchainImage(X.troca[o], &ri);
            pv[o] = (XrCompositionLayerProjectionView){.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW, .pose = vw[o].pose,
                                                       .fov = vw[o].fov,
                                                       .subImage = {.swapchain = X.troca[o], .imageRect = {{0, 0}, {X.w, X.h}}}};
            desenhou = o + 1;
        }
        if (X.tem_tempo) glEndQuery(0x88BF);
        repete = desenhou == 2 && so_jogo ? (menu_visivel() ? (hz_agora() > 100) : 3) : 0;   /* com o menu aberto a 120: 60 desenhos */
    }
    XrFrameEndInfo ei = {.type = XR_TYPE_FRAME_END_INFO, .displayTime = fs.predictedDisplayTime,
                         .environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE,
                         .layerCount = desenhou == 2 ? (quarto ? 2 : 1) : 0,
                         .layers = camadas};
    confere(xrEndFrame(X.se, &ei), "terminar o quadro");

    if (agora - relato > 5000) {
        relatar((agora - relato) / 1000.0, quadros_xr);
        quadros_xr = 0;
        relato = agora;
    }
}

/* -- o cabo entrou com tudo no Wi-Fi ---------------------------------------------------
 * O Android avisa quando a porta USB liga a um computador (ou console). Ai a biblioteca refaz a ligacao, e o PS5 tenta o cabo
 * primeiro; se vier por ele, o video, a cabeca e as maos passam tambem. No cabo de um PC nada muda: volta pelo Wi-Fi. */
static int usb_ligado(JNIEnv *e, jobject atividade)
{
    jclass cf = (*e)->FindClass(e, "android/content/IntentFilter"), ca = (*e)->GetObjectClass(e, atividade);
    jstring nome = (*e)->NewStringUTF(e, "android.hardware.usb.action.USB_STATE"), extra = (*e)->NewStringUTF(e, "configured");
    jobject filtro = (*e)->NewObject(e, cf, (*e)->GetMethodID(e, cf, "<init>", "(Ljava/lang/String;)V"), nome);
    jobject i = (*e)->CallObjectMethod(e, atividade, (*e)->GetMethodID(e, ca, "registerReceiver",
                    "(Landroid/content/BroadcastReceiver;Landroid/content/IntentFilter;)Landroid/content/Intent;"), NULL, filtro);
    int r = -1;
    if (!(*e)->ExceptionCheck(e) && i)
        r = (*e)->CallBooleanMethod(e, i, (*e)->GetMethodID(e, (*e)->GetObjectClass(e, i), "getBooleanExtra", "(Ljava/lang/String;Z)Z"), extra, JNI_FALSE);
    if ((*e)->ExceptionCheck(e)) { (*e)->ExceptionClear(e); r = -1; }
    return r;
}

/* a carga do Quest: o Android guarda o ultimo aviso, e so pedir */
static int ler_bateria(JNIEnv *e, jobject atividade)
{
    jclass cf = (*e)->FindClass(e, "android/content/IntentFilter"), ca = (*e)->GetObjectClass(e, atividade);
    jobject filtro = (*e)->NewObject(e, cf, (*e)->GetMethodID(e, cf, "<init>", "(Ljava/lang/String;)V"), (*e)->NewStringUTF(e, "android.intent.action.BATTERY_CHANGED"));
    jobject i = (*e)->CallObjectMethod(e, atividade, (*e)->GetMethodID(e, ca, "registerReceiver",
                    "(Landroid/content/BroadcastReceiver;Landroid/content/IntentFilter;)Landroid/content/Intent;"), NULL, filtro);
    int r = -1;
    if (!(*e)->ExceptionCheck(e) && i) {
        jmethodID m = (*e)->GetMethodID(e, (*e)->GetObjectClass(e, i), "getIntExtra", "(Ljava/lang/String;I)I");
        const int n = (*e)->CallIntMethod(e, i, m, (*e)->NewStringUTF(e, "level"), -1), de = (*e)->CallIntMethod(e, i, m, (*e)->NewStringUTF(e, "scale"), 100);
        const int na = (*e)->CallIntMethod(e, i, m, (*e)->NewStringUTF(e, "status"), 0);
        if (n >= 0 && de > 0) r = n * 100 / de + (na == 2 || na == 5 ? 1000 : 0);   /* carregando ou cheio */
    }
    if ((*e)->ExceptionCheck(e)) { (*e)->ExceptionClear(e); r = -1; }
    return r;
}

static void *vigiar_cabo(void *x)
{
    ANativeActivity *a = x;
    JNIEnv *e = NULL;
    if ((*a->vm)->AttachCurrentThread(a->vm, &e, NULL) != JNI_OK) return NULL;
    int antes = -2, tentar = 0, sobras = 0;
    for (;; sleep(2)) {
        if ((*e)->PushLocalFrame(e, 32) != 0) { (*e)->ExceptionClear(e); continue; }
        const int agora = usb_ligado(e, a->clazz);
        atomic_store(&g_bateria, ler_bateria(e, a->clazz));
        (*e)->PopLocalFrame(e, NULL);
        if (agora != antes) {
            LOGI("cabo USB: %s", agora == 1 ? "ligado" : agora == 0 ? "solto" : "nao sei");
            tentar = agora == 1 ? 14 : 0;   /* 28 s: o PS5 leva alguns segundos para reconhecer o Quest */
            sobras = 3 * 5;
            antes = agora;
        }
        if (tentar && --tentar % 3 == 0 && biblio_tentar_cabo()) tentar = 0;
        /* a biblioteca ja no cabo e o video ainda no Wi-Fi (ligou depois dela): ate 3 vezes por encaixe, a cada 10 s */
        if (agora == 1 && !tentar && sobras && --sobras % 5 == 0 && biblio_no_cabo()) {
            video_largar_wifi();
            rede_largar_wifi();
        }
    }
    return NULL;
}

/* -- Android ------------------------------------------------------------------------- */
static void ao_comando(struct android_app *app, int32_t cmd)
{
    (void)app;
    if (cmd == APP_CMD_RESUME) LOGI("app: na frente");
    else if (cmd == APP_CMD_PAUSE) LOGI("app: pausado");
    else if (cmd == APP_CMD_DESTROY) LOGI("app: fechando");
}

void android_main(struct android_app *app)
{
    app->onAppCmd = ao_comando;
    LOGI("NexoVR " APP_VERSAO ": comecando (portas %d UDP/TCP, %d TCP; som na %d do PS5)", PORTA_CONTROLE, PORTA_VIDEO, PORTA_SOM);
    ver_modelo();
    ajustes_ler(app->activity->externalDataPath);
    rede_iniciar(app->activity->externalDataPath);
    biblio_iniciar();
    atu_iniciar(app->activity);
    video_iniciar();
    som_iniciar();
    pthread_t tc;
    if (pthread_create(&tc, NULL, vigiar_cabo, app->activity) == 0) pthread_detach(tc);
    const int xr_ok = xr_iniciar(app) == 0;
    if (!xr_ok) LOGW("OpenXR nao abriu: o app fica so com a rede ligada");

    while (!app->destroyRequested) {
        const int espera = X.rodando ? 0 : 100;
        for (int tempo = espera;;) {
            int ev = 0;
            struct android_poll_source *src = NULL;
            if (ALooper_pollOnce(tempo, NULL, &ev, (void **)&src) < 0) break;
            if (src) src->process(app, src);
            if (app->destroyRequested) break;
            tempo = 0;
        }
        if (app->destroyRequested) break;
        video_cuidar_leitor();
        if (!xr_ok) continue;
        eventos_xr(app);
        if (X.rodando) quadro();
    }
    LOGI("NexoVR: saindo");
    if (X.se) xrDestroySession(X.se);
    if (X.in) xrDestroyInstance(X.in);
    _exit(0);   /* sem destruir travas que o som ainda usa (exit travava em "mutex destroyed"); as threads acabam junto */
}
