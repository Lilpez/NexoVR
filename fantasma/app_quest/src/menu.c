/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR) and the authors credited below and in CREDITS.md. Additional terms: see NOTICE.md
 * O menu do NexoVR: um painel curvo a 1,5 m, abas Conexao / Biblioteca / Configuracoes,
 * a barra de baixo (fechada so icones, aberta com nomes) e o laser do controle. Durante o jogo, um aviso pequeno por
 * cima da imagem (conexao instavel, bateria, dicas, medidas), sem trocar de tela.
 * Textos em ingles e portugues. */
#include "nexo.h"
#include "atualizar.h"
#include "relatar.h"
#include "aparelho.h"
#include "marca_nome.h"

#define GL_GLEXT_PROTOTYPES
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

/* -- medidas do desenho (as mesmas do nexovr_quest_menu2.py) ------------------------- */
#define LW 1320.0f
#define LH 924.0f
#define PH 780.0f
#define BARRA_Y 806.0f
#define BARRA_H 68.0f
#define RAIO_PADRAO 1.5f
#define PEGA_Y 890.0f                    /* a alca de mover o painel, embaixo da barra */
static float s_raio = RAIO_PADRAO;       /* distancia do painel (a alca + analogico muda) */
#define RAIO s_raio
#define LARG_M 1.65f

#define C_PAINEL 0xff161920u
#define C_LINHA 0xff282d38u
#define C_BOTAO 0xff222630u
#define C_VI 0xff9678ffu
#define C_BRANCO 0xffecf1fau
#define C_MUTE 0xff7a8492u
#define C_SUAVE 0xffbec4ceu
#define C_VERDE 0xff58d68du
#define C_ERRO 0xffff7a7au
#define C_MARINHO 0xff1b2340u

ajustes_t g_aj = {.p = {.nitidez = 1, .volume = 100}, .kbps = KBPS_PADRAO, .vibrar = 1, .dicas = 1, .sons = 1};
_Atomic int g_menu_aberto = 1;
float g_stat[4];   /* video por s, cabeca ao desenho ms, ida e volta ms, Hz do Quest */
static char s_arquivo[512], s_pasta[400];
void entrada_analogico(int m, float xy[2]);   /* entrada.c */
float entrada_segura(void);
int entrada_recentrou(void);
double desenho_silencio(double agora);         /* desenho.c */

/* -- textos -------------------------------------------------------------------------- */
enum {
    T_CONEXAO, T_BIBLIOTECA, T_CONFIG, T_CONECTADO, T_PROCURANDO, T_ABRIR_BIB, T_AJ1, T_AJ2, T_AJ3, T_SEM_PS5,
    T_CARREGANDO, T_SEM_JOGOS, T_ABRINDO, T_JOGANDO_AGORA, T_NAO_ABRIU, T_IMAGEM, T_SOM, T_CONTROLES, T_LINGUA,
    T_AVANCADO, T_SOBRE, T_BITRATE, T_NITIDEZ, T_DESL, T_LEVE, T_FORTE, T_VOLUME, T_VIBRACAO, T_LIGADA, T_APOIE,
    T_GRATIS, T_APOIE2, T_VERSAO, T_CREDITOS_V, T_B_JOGO, T_B_TELA, T_B_CENTRO, T_B_AMBIENTE, T_ESCURO, T_QUARTO,
    T_VR1_MARCA, T_CURTINDO, T_LEMB1, T_LEMB2, T_APOIAR, T_AGORA_NAO, T_MENU_COMPLETO, T_FECHAR_TELA, T_CONECTANDO_TV,
    T_INICIANDO, T_ESPERA, T_SEM_IMAGEM, T_SEM_IMAGEM2, T_SEM_TV2, T_CODEC, T_MENU, T_JOGO_ABERTO, T_B_FORMA, T_CURVO,
    T_PLANO, T_Q_CAIU2, T_Q_ESPERA, T_Q_DEMORA, T_Q_DUAL, T_CABO, T_WIFI, T_TESTAR, T_TESTANDO, T_TESTE_NAO,
    T_TESTE_JOGO, T_ATUALIZAR, T_QUAL_AUTO, T_CORES, T_NATURAL, T_VIVAS, T_SONS, T_LIGADO, T_DICAS, T_RES, T_DEBUG,
    T_SO_Q3, T_SO_Q2, T_TROCAR, T_CLOSE_GAME, T_CLOSE_ASK, T_CLOSE_SAVE, T_BAT_BAIXA, T_RELATAR, T_RELATAR_OK, T_RELATAR_NAO, T_VR1_RECADO, T_TIPO_TODOS, T_ATUALIZANDO,
    T_GUARDAR, T_DICA1, T_DICA2, T_RECENTRADO, T_BIT_SO_CABO, T_DESLA, T_PRONTO, T_N_RECEBENDO, T_N_ATRASO, T_N_QUADROS,
    T_BATERIA_C, T_VIDEO, T_CONECTE, T_CABO_B, T_WIFI_B, T_VELOC, T_JOGOS, T_ATIVO, T_NAO_ACHOU, T_POR_OLHO_V,
    T_RESERVA, T_DESCON, T_LIGACAO, T_WIFI_RES, T_SEM_CABO, T_AUTOM, T_MANUAL, T_N_JOGOS, T_1_JOGO, T_PERDIDOS,
    T_VR1_TITULO, T_BIT_NOTA, T_MBPS, T_POR_OLHO, T_L_MENU, T_L_MENU_V, T_L_CENTRO_V, T_L_OPTIONS, T_L_OPTIONS_V,
    T_NAVEGADOR, T_SEM_NAV, T_TESTE_FEITO, T_TV_SO, T_AJUSTES, T_ABERTO_PS5,
    T_ACHOU5, T_FALTA_LIGAR, T_B_LIGAR, T_B_IP, T_NOVISSIMA, T_TEM_JOGO, T_FECHE1,
    T_FECHE2, T_B_FECHEI, T_B_NENHUM, T_LIGANDO_EM, T_UM_MIN, T_NAO_ABRA, T_B_CANCELAR, T_ESPERANDO,
    T_LIGANDO5, T_LIGANDO5B, T_NOVA, T_B_ATU, T_FECHE_ATU, T_BAIXANDO,
    T_CONFIRME, T_BAIXAR_NAO, T_IP_TIT, T_IP_ONDE, T_B_PROCURAR, T_IP_RUIM, T_IP_NAO, T_LIGOU_NAO, T_LIGOU,
    T_REL_JOGO, T_REL_NENHUM, T_REL_N1, T_REL_N2, T_REL_ENVIAR, T_REL_INDO, T_REL_FOI,
    T_REL_COD, T_REL_OK, T_REL_ESPACO, T_REL_VAZIO, T_REL_DICA, N_T
};
static const char *const TX[N_T][2] = {   /* ingles, portugues */
    [T_CONEXAO] = {"Connection", "Conexão"},
    [T_BIBLIOTECA] = {"Library", "Biblioteca"},
    [T_CONFIG] = {"Settings", "Configurações"},
    [T_CONECTADO] = {"Connected", "Conectado"},
    [T_PROCURANDO] = {"Looking for the PS5", "Procurando o PS5"},
    [T_ABRIR_BIB] = {"Choose a game", "Escolher um jogo"},
    [T_AJ1] = {"1. Start NexoVR on the PS5", "1. Ligue o NexoVR no PS5"},
    [T_AJ2] = {"2. Plug in the cable or join the same network", "2. Ligue o cabo ou entre na mesma rede"},
    [T_AJ3] = {"3. Choose a game", "3. Escolha um jogo"},
    [T_SEM_PS5] = {"Connect to the PS5 to see your games.", "Conecte ao PS5 para ver os seus jogos."},
    [T_CARREGANDO] = {"Loading your games...", "Carregando os seus jogos..."},
    [T_SEM_JOGOS] = {"No PS VR2 games found on this PS5.", "Nenhum jogo de PS VR2 neste PS5."},
    [T_ABRINDO] = {"Opening...", "Abrindo..."},
    [T_JOGANDO_AGORA] = {"Playing now", "Jogando agora"},
    [T_NAO_ABRIU] = {"Couldn't open", "Não abriu"},
    [T_IMAGEM] = {"Image", "Imagem"},
    [T_SOM] = {"Sound", "Som"},
    [T_CONTROLES] = {"Controls", "Controles"},
    [T_LINGUA] = {"Language", "Idioma"},
    [T_AVANCADO] = {"Advanced", "Avançado"},
    [T_SOBRE] = {"About", "Sobre"},
    [T_BITRATE] = {"Bitrate", "Bitrate"},
    [T_NITIDEZ] = {"Sharpening", "Nitidez"},
    [T_DESL] = {"Off", "Desligado"},
    [T_LEVE] = {"Light", "Leve"},
    [T_FORTE] = {"Strong", "Forte"},
    [T_VOLUME] = {"Game volume", "Volume do jogo"},
    [T_VIBRACAO] = {"Vibration", "Vibração"},
    [T_LIGADA] = {"On", "Ligada"},
    [T_APOIE] = {"Support NexoVR", "Apoie o NexoVR"},
    [T_GRATIS] = {"It's free.", "Ele é de graça."},
    [T_APOIE2] = {"Your support keeps it going.", "Seu apoio ajuda a continuar."},
    [T_VERSAO] = {"Version", "Versão"},
    [T_CREDITOS_V] = {"Made by LPZ · uses code from Ghost VR, VIVR and PS5VR", "Feito por LPZ · usa código do Ghost VR, VIVR e PS5VR"},
    [T_B_JOGO] = {"Back to game", "Voltar ao jogo"},
    [T_B_TELA] = {"PS5 screen", "Tela do PS5"},
    [T_B_CENTRO] = {"Recenter", "Recentralizar"},
    [T_B_AMBIENTE] = {"Environment", "Ambiente"},
    [T_ESCURO] = {"Dark", "Escuro"},
    [T_QUARTO] = {"Your room", "Seu quarto"},
    [T_VR1_MARCA] = {"experimental", "experimental"},
    [T_CURTINDO] = {"Enjoying NexoVR?", "Curtindo o NexoVR?"},
    [T_LEMB1] = {"It's free. If you'd like, support the project", "Ele é de graça. Se quiser, apoie o projeto"},
    [T_LEMB2] = {"so it keeps getting better.", "para ele continuar melhorando."},
    [T_APOIAR] = {"Support", "Apoiar"},
    [T_AGORA_NAO] = {"Not now", "Agora não"},
    [T_MENU_COMPLETO] = {"Full menu", "Menu completo"},
    [T_FECHAR_TELA] = {"Close PS5 screen", "Fechar a tela do PS5"},
    [T_CONECTANDO_TV] = {"Connecting to the PS5 screen...", "Conectando à tela do PS5..."},
    [T_INICIANDO] = {"Starting the game...", "Iniciando o jogo..."},
    [T_ESPERA] = {"This takes a few seconds. The game shows up here on its own.", "Leva alguns segundos. O jogo aparece aqui sozinho."},
    [T_SEM_IMAGEM] = {"The game opened, but the image didn't arrive.", "O jogo abriu, mas a imagem não chegou."},
    [T_SEM_IMAGEM2] = {"Close the game on the PS5 and open it again.", "Feche o jogo no PS5 e abra de novo."},
    [T_SEM_TV2] = {"Is the NexoVR capture running on the PS5?", "A captura do NexoVR está rodando no PS5?"},
    [T_CODEC] = {"Codec", "Codec"},
    [T_MENU] = {"Menu", "Menu"},
    [T_JOGO_ABERTO] = {"The game is open on the PS5. It shows up here when VR starts.", "O jogo está aberto no PS5. Ele aparece aqui quando o VR começar."},
    [T_B_FORMA] = {"Menu", "Menu"},
    [T_CURVO] = {"Curved", "Curvo"},
    [T_PLANO] = {"Flat", "Plano"},
    [T_Q_CAIU2] = {"Reconnecting...", "Reconectando..."},
    [T_Q_ESPERA] = {"Waiting for the game image", "Esperando a imagem do jogo"},
    [T_Q_DEMORA] = {"Move closer to the router, or plug in the cable", "Chegue mais perto do roteador, ou ligue o cabo"},
    [T_Q_DUAL] = {"Game paused? Turn on the DualSense", "O jogo pausou? Ligue o DualSense"},
    [T_CABO] = {"USB cable", "Cabo USB"},
    [T_WIFI] = {"Wi-Fi", "Wi-Fi"},
    [T_TESTAR] = {"Test connection", "Testar a conexão"},
    [T_TESTANDO] = {"Measuring...", "Medindo..."},
    [T_TESTE_NAO] = {"Couldn't measure. Update NexoVR on the PS5 and try again.", "Não deu para medir. Atualize o NexoVR no PS5 e tente de novo."},
    [T_TESTE_JOGO] = {"Close the game to test the connection.", "Feche o jogo para testar a conexão."},
    [T_ATUALIZAR] = {"Update this app", "Atualizar este app"},
    [T_QUAL_AUTO] = {"Auto", "Auto"},
    [T_CORES] = {"Colors", "Cores"},
    [T_NATURAL] = {"Natural", "Naturais"},
    [T_VIVAS] = {"Vivid", "Vivas"},
    [T_SONS] = {"Menu sounds", "Sons do menu"},
    [T_LIGADO] = {"On", "Ligado"},
    [T_DICAS] = {"Tips when a game starts", "Dicas ao abrir um jogo"},
    [T_RES] = {"Resolution", "Resolução"},
    [T_DEBUG] = {"On-screen info", "Informações na tela"},
    [T_SO_Q3] = {"This resolution needs a Quest 3", "Esta resolução precisa de um Quest 3"},
    [T_SO_Q2] = {"Only on Quest 2 or newer", "Só no Quest 2 ou mais novo"},
    [T_TROCAR] = {"Switch game", "Trocar de jogo"},
    [T_CLOSE_GAME] = {"Close game", "Fechar o jogo"},
    [T_CLOSE_ASK] = {"Close the game?", "Fechar o jogo?"},
    [T_CLOSE_SAVE] = {"Anything you haven't saved is lost.", "O que não foi salvo se perde."},
    [T_BAT_BAIXA] = {"Quest battery low", "Bateria do Quest fraca"},
    [T_RELATAR] = {"Report a problem", "Relatar um problema"},
    [T_RELATAR_OK] = {"Couldn't send it. It was saved on the Quest; try again later.", "Não deu para enviar. Ficou guardado no Quest; tente de novo depois."},
    [T_RELATAR_NAO] = {"Couldn't save the file.", "Não deu para guardar o arquivo."},
    [T_VR1_RECADO] = {"Some PS VR1 games may not open or may close by themselves.", "Alguns jogos de PS VR1 podem não abrir ou fechar sozinhos."},
    [T_TIPO_TODOS] = {"All", "Todos"},
    [T_ATUALIZANDO] = {"Updating. NexoVR closes; open it again in a moment.", "Atualizando. O NexoVR fecha; abra de novo em instantes."},
    [T_GUARDAR] = {"Write", "Escrever"},
    [T_DICA1] = {"Menu button: NexoVR menu. Hold it: recenter", "Botão de menu: menu do NexoVR. Segure: recentralizar"},
    [T_DICA2] = {"Both thumbsticks together: Options", "Os dois analógicos juntos: Options"},
    [T_RECENTRADO] = {"Recentered", "Centralizado"},
    [T_BIT_SO_CABO] = {"125 and 150 only over the USB cable", "125 e 150 só no cabo USB"},
    [T_DESLA] = {"Off", "Desligada"},
    [T_PRONTO] = {"Ready", "Pronto"},
    [T_N_RECEBENDO] = {"Receiving", "Recebendo"},
    [T_N_ATRASO] = {"Delay", "Atraso"},
    [T_N_QUADROS] = {"Frames", "Quadros"},
    [T_BATERIA_C] = {"Battery", "Bateria"},
    [T_VIDEO] = {"Video", "Vídeo"},
    [T_CONECTE] = {"Connect with the USB cable or over Wi-Fi", "Conecte pelo cabo USB ou pelo Wi-Fi"},
    [T_CABO_B] = {"Best image", "Melhor imagem"},
    [T_WIFI_B] = {"Same network as the PS5", "Mesma rede do PS5"},
    [T_VELOC] = {"Speed", "Velocidade"},
    [T_JOGOS] = {"Games", "Jogos"},
    [T_ATIVO] = {"Active", "Ativo"},
    [T_NAO_ACHOU] = {"Not found", "Não encontrado"},
    [T_POR_OLHO_V] = {"%d x %d per eye", "%d x %d por olho"},
    [T_RESERVA] = {"Backup", "Reserva"},
    [T_DESCON] = {"Not connected", "Desconectado"},
    [T_LIGACAO] = {"Connection", "Ligação"},
    [T_WIFI_RES] = {"Wi-Fi as backup", "Wi-Fi de reserva"},
    [T_SEM_CABO] = {"No cable", "Sem cabo"},
    [T_AUTOM] = {"Automatic", "Automático"},
    [T_MANUAL] = {"Your choice", "Escolhido por você"},
    [T_N_JOGOS] = {"%d games", "%d jogos"},
    [T_1_JOGO] = {"%d game", "%d jogo"},
    [T_PERDIDOS] = {"Lost", "Perdidos"},
    [T_VR1_TITULO] = {"Experimental", "Experimental"},
    [T_BIT_NOTA] = {"125 and 150 only over USB", "125 e 150 só no cabo USB"},
    [T_MBPS] = {"In Mbps", "Em Mbps"},
    [T_POR_OLHO] = {"Per eye", "Por olho"},
    [T_L_MENU] = {"Open the menu", "Abrir o menu"},
    [T_L_MENU_V] = {"Tap the menu button", "Toque no botão de menu"},
    [T_L_CENTRO_V] = {"Hold the menu button", "Segure o botão de menu"},
    [T_L_OPTIONS] = {"Options button", "Botão Options"},
    [T_L_OPTIONS_V] = {"Press both thumbsticks", "Aperte os dois analógicos"},
    [T_NAVEGADOR] = {"Open in browser", "Abrir no navegador"},
    [T_SEM_NAV] = {"Couldn't open the browser. Use the code beside it.", "Não deu para abrir o navegador. Use o código ao lado."},
    [T_TESTE_FEITO] = {"Done: automatic bitrate matches your connection", "Pronto: o bitrate automático segue a sua conexão"},
    [T_TV_SO] = {"Close the VR game to see the PS5 screen", "Feche o jogo VR para ver a tela do PS5"},
    [T_AJUSTES] = {"Quick settings", "Ajustes"},
    [T_ABERTO_PS5] = {"Open on the PS5", "Aberto no PS5"},
    [T_REL_JOGO] = {"Game: %s", "Jogo: %s"},
    [T_REL_NENHUM] = {"none opened", "nenhum aberto"},
    [T_REL_N1] = {"The app and PS5 logs go with it,", "O registro do app e do PS5 vai junto,"},
    [T_REL_N2] = {"without your network addresses.", "sem endereços da sua rede."},
    [T_REL_ENVIAR] = {"Send", "Enviar"},
    [T_REL_INDO] = {"Sending", "Enviando"},
    [T_REL_FOI] = {"Report sent", "Relato enviado"},
    [T_REL_COD] = {"Thank you. Report code: %s", "Obrigado. Código do relato: %s"},
    [T_REL_OK] = {"Done", "Pronto"},
    [T_REL_ESPACO] = {"space", "espaço"},
    [T_REL_VAZIO] = {"Write what happened first", "Escreva antes o que aconteceu"},
    [T_REL_DICA] = {"What happened?", "O que aconteceu?"},
    [T_ACHOU5] = {"PS5 found", "PS5 encontrado"},
    [T_FALTA_LIGAR] = {"NexoVR is not running on it yet", "Falta ligar o NexoVR nele"},
    [T_B_LIGAR] = {"Start on PS5", "Ligar no PS5"},
    [T_B_IP] = {"Enter the IP", "Digitar o IP"},
    [T_NOVISSIMA] = {"Latest version", "Versão mais nova"},
    [T_TEM_JOGO] = {"Is a game open on the PS5?", "Tem jogo aberto no PS5?"},
    [T_FECHE1] = {"Close it before starting NexoVR.", "Feche antes de ligar o NexoVR."},
    [T_FECHE2] = {"With a game open, the PS5 can crash.", "Com jogo aberto, o PS5 pode travar."},
    [T_B_FECHEI] = {"I just closed it", "Fechei agora"},
    [T_B_NENHUM] = {"None open", "Nenhum aberto"},
    [T_LIGANDO_EM] = {"Starting in %d s", "Ligando em %d s"},
    [T_UM_MIN] = {"The PS5 needs 1 minute after closing a game", "O PS5 precisa de 1 minuto depois de fechar um jogo"},
    [T_NAO_ABRA] = {"Don't open any game now", "Não abra nenhum jogo agora"},
    [T_B_CANCELAR] = {"Cancel", "Cancelar"},
    [T_ESPERANDO] = {"Waiting", "Esperando"},
    [T_LIGANDO5] = {"Starting on the PS5", "Ligando no PS5"},
    [T_LIGANDO5B] = {"The PS5 shows a message when it is ready", "O PS5 mostra um aviso quando estiver pronto"},
    [T_NOVA] = {"New version", "Versão nova"},
    [T_B_ATU] = {"Update", "Atualizar"},
    [T_FECHE_ATU] = {"Close the game to update", "Feche o jogo para atualizar"},
    [T_BAIXANDO] = {"Downloading %d%%", "Baixando %d%%"},
    [T_CONFIRME] = {"Confirm the installation", "Confirme a instalação"},
    [T_BAIXAR_NAO] = {"Couldn't update. Try again, or download it from the NexoVR page.", "Não deu para atualizar. Tente de novo, ou baixe pela página do NexoVR."},
    [T_IP_TIT] = {"PS5 IP address", "IP do PS5"},
    [T_IP_ONDE] = {"On the PS5: Settings, Network, Connection status", "No PS5: Configurações, Rede, Status da conexão"},
    [T_B_PROCURAR] = {"Search", "Procurar"},
    [T_IP_RUIM] = {"Check the numbers. Example: 192.168.1.20", "Confira os números. Exemplo: 192.168.1.20"},
    [T_IP_NAO] = {"No answer. Is the PS5 jailbroken, with the payload loader running?", "Não respondeu. O PS5 está desbloqueado, com o receptor de payloads ligado?"},
    [T_LIGOU_NAO] = {"It didn't start. Check the PS5 and try again.", "Não ligou. Veja o PS5 e tente de novo."},
    [T_LIGOU] = {"NexoVR is running on the PS5", "NexoVR ligado no PS5"},
};
static char s_lingua_quest[8];
static int pt(void) { return g_aj.lingua == 2 || (g_aj.lingua == 0 && !strncmp(s_lingua_quest, "pt", 2)); }
static const char *T(int k) { return TX[k][pt()]; }

/* -- ajustes --------------------------------------------------------------------------- */
/* -- o que o Quest lembra de cada jogo: favorito e a ultima vez que foi aberto ------------ */
static struct { char id[16]; int fav; long long uso; } s_meta[96];
static int s_nmeta, s_meta_versao;
static char s_arquivo_jogos[512];
static int meta_de(const char *id, int criar)
{
    for (int i = 0; i < s_nmeta; i++)
        if (!strcmp(s_meta[i].id, id)) return i;
    if (!criar || s_nmeta >= 96) return -1;
    memset(&s_meta[s_nmeta], 0, sizeof s_meta[0]);
    snprintf(s_meta[s_nmeta].id, 16, "%s", id);
    return s_nmeta++;
}
static void meta_ler(void)
{
    FILE *f = fopen(s_arquivo_jogos, "r");
    if (!f) return;
    char id[16];
    int fav;
    long long uso;
    while (fscanf(f, "%15s %d %lld", id, &fav, &uso) == 3) {
        const int i = meta_de(id, 1);
        if (i >= 0) { s_meta[i].fav = fav != 0; s_meta[i].uso = uso; }
    }
    fclose(f);
}
static void meta_gravar(void)
{
    s_meta_versao++;
    FILE *f = fopen(s_arquivo_jogos, "w");
    if (!f) return;
    for (int i = 0; i < s_nmeta; i++)
        if (s_meta[i].fav || s_meta[i].uso) fprintf(f, "%s %d %lld\n", s_meta[i].id, s_meta[i].fav, s_meta[i].uso);
    fclose(f);
}

static char s_jogo[16];                     /* o jogo aberto agora */
static int entre(int v, int a, int b, int padrao) { return v < a || v > b ? padrao : v; }
static void perfil_acertar(perfil_t *p)
{
    p->nitidez = entre(p->nitidez, 0, 2, 1);
    p->volume = entre(p->volume, 0, 100, 100);
    p->cores = entre(p->cores, 0, 1, 0);
}
void ajustes_ler(const char *pasta)
{
    snprintf(s_pasta, sizeof s_pasta, "%s", pasta ? pasta : ".");
    snprintf(s_arquivo, sizeof s_arquivo, "%s/nexovr.txt", pasta ? pasta : ".");
    snprintf(s_arquivo_jogos, sizeof s_arquivo_jogos, "%s/nexovr_jogos.txt", pasta ? pasta : ".");
    FILE *f = fopen(s_arquivo, "r");
    if (!f) { meta_ler(); return; }
    char l[96];
    while (fgets(l, sizeof l, f)) {
        int v;
        char k[32];
        if (sscanf(l, "%31[^=]=%d", k, &v) != 2) continue;
#define A(n) if (!strcmp(k, #n)) g_aj.n = v;
#define B(n) if (!strcmp(k, #n)) g_aj.p.n = v;
        B(nitidez) B(cores)
#undef B
        if (!strcmp(k, "som")) g_aj.p.volume = v;   /* 0 a 100 */
        if (!strcmp(k, "volume")) g_aj.p.volume = v == 0 ? 35 : v == 1 ? 60 : 100;   /* de antes: baixo, medio, alto */
        A(qual) A(kbps) A(teto_wifi) A(teto_cabo) A(vibrar) A(ambiente) A(lingua) A(sessoes) A(lembrete) A(programa)
        A(res) A(nivel) A(teto) A(debug) A(dicas) A(sons) A(apresentou) A(bib_tipo)
        A(bib_lista) A(plano) A(pos_alt) A(pos_dist)
#undef A
    }
    fclose(f);
    g_aj.bib_lista = g_aj.bib_lista == 1;
    g_aj.plano = g_aj.plano == 1;
    if (g_aj.pos_alt < -100 || g_aj.pos_alt > 100) g_aj.pos_alt = 0;
    if (g_aj.pos_dist < 80 || g_aj.pos_dist > 300) g_aj.pos_dist = 0;
    if (g_aj.pos_dist) s_raio = (float)g_aj.pos_dist / 100.0f;
    meta_ler();
    perfil_acertar(&g_aj.p);
    g_aj.kbps = entre(g_aj.kbps, 5000, 150000, KBPS_PADRAO);
    g_aj.teto_wifi = entre(g_aj.teto_wifi, 30000, 100000, 0);
    g_aj.teto_cabo = entre(g_aj.teto_cabo, 70000, 150000, 0);
    g_aj.qual = g_aj.qual == 3;   /* 1 e 2 eram de uma versao anterior: ficam na automatica */
    g_aj.qual *= 3;
    g_aj.res = ap_res(g_modelo.tipo, g_aj.res);
    if (g_aj.qual && g_aj.kbps < 70000) g_aj.kbps = 70000;   /* 30 e 50 tambem: so a automatica desce ate la */
    g_aj.nivel = entre(g_aj.nivel, 0, 6, 0);
    g_aj.teto = entre(g_aj.teto, 0, 6, 0);
    g_aj.bib_tipo = entre(g_aj.bib_tipo, 0, 2, 0);
    g_aj.hz = 0;   /* a taxa da tela e sempre automatica (multiplo do jogo): 120 num jogo de 90 so piora */
    LOGI("ajustes: qualidade %d, %d kbps, tela %d (achou %d), por programa %d", g_aj.qual, g_aj.kbps, g_aj.res, g_aj.nivel, g_aj.programa);
}

void ajustes_gravar(void)
{
    FILE *f = fopen(s_arquivo, "w");
    if (!f) return;
#define A(n) fprintf(f, #n "=%d\n", g_aj.n);
#define B(n) fprintf(f, #n "=%d\n", g_aj.p.n);
    B(nitidez) B(cores)
    fprintf(f, "som=%d\n", g_aj.p.volume);
    A(qual) A(kbps) A(teto_wifi) A(teto_cabo) A(vibrar) A(ambiente) A(lingua) A(sessoes) A(lembrete) A(programa)
    A(res) A(nivel) A(teto) A(debug) A(dicas) A(sons) A(apresentou) A(bib_tipo)
    A(bib_lista) A(plano) A(pos_alt) A(pos_dist)
#undef A
#undef B
    fclose(f);
}

/* Qualidade automatica: no Wi-Fi parte do que o teste achou (ou 70 Mbps) e desce um passo quando a conexao engasga; volta
 * depois de um tempo liso. */
static const int WIFI[4] = {30000, 50000, 70000, 100000}, CABO[4] = {70000, 100000, 125000, 150000};
static const int BIT[4] = {70000, 100000, 125000, 150000};   /* os dois ultimos, so pelo cabo */
static int s_corte;
int ajuste_kbps(void)
{
    const int cabo = rede_no_cabo();
    if (g_aj.qual) return cabo || g_aj.kbps <= 100000 ? g_aj.kbps : 100000;
    if (cabo) return ap_kbps(g_modelo.tipo, 1, g_aj.teto_cabo ? g_aj.teto_cabo : KBPS_CABO);
    const int t = ap_kbps(g_modelo.tipo, 0, g_aj.teto_wifi ? g_aj.teto_wifi : KBPS_PADRAO);
    int i = 3;
    while (i > 0 && WIFI[i] > t) i--;
    i -= s_corte;
    return WIFI[i < 0 ? 0 : i];
}
float ajuste_nitidez(void) { const int n = g_aj.p.nitidez; return n == 0 ? 0.0f : n == 2 ? 0.5f : NIT_PADRAO; }
float ajuste_volume(void) { return (float)g_aj.p.volume / 100.0f; }
void ajuste_cor(float cor[3])
{
    const perfil_t *p = &g_aj.p;
    cor[0] = 0;
    cor[1] = p->cores ? 1.07f : 1.0f;
    cor[2] = p->cores ? 1.18f : 1.0f;
}

/* -- alvos do laser ------------------------------------------------------------------- */
enum { A_NADA, A_ABA, A_JOGO, A_PAG, A_SEC, A_OPC, A_BARRA, A_BARRA_AREA, A_ABRIR_BIB, A_LEMB_SIM, A_LEMB_NAO, A_MINI, A_FAV,
       A_SAIR_ESPERA, A_PEGAR, A_TRAVADA, A_TESTAR, A_ATUALIZAR, A_RELATAR, A_APOIAR, A_VOLUME,
       A_LIGAR, A_DIGITAR, A_PERGUNTA, A_CANCELAR, A_NOVA, A_TECLA, A_PROCURAR, A_FECHAR, A_LETRA, A_REL,
       A_CLOSE_GAME };
typedef struct { float x, y, w, h; int tipo, a, b; } alvo_t;
static alvo_t s_alvos[128];
static int s_nalvos;
static void alvo(float x, float y, float w, float h, int tipo, int a, int b)
{
    if (s_nalvos < 128) s_alvos[s_nalvos++] = (alvo_t){x, y, w, h, tipo, a, b};
}

/* -- estado ----------------------------------------------------------------------------- */
static struct {
    int aba, sec, pagina, lembrete;
    int ajustes;         /* o segundo painel do menu lateral */
    int hover_tipo, hover_a, hover_b, barra_aberta;
    char abrindo[16];
    int modo;            /* MODO_* */
    double clique_ms;    /* quando pediu para abrir o jogo */
    int dispensou;       /* saiu da tela de espera do jogo aberto (vale ate a imagem chegar ou o jogo mudar) */
    char espera[16];     /* o jogo da tela de espera: o que foi pedido, ou o que esta aberto no PS5 sem imagem */
} M = {.aba = 1};
enum { MODO_CHEIO, MODO_MINI, MODO_TV };
static int s_carregando, s_sem_imagem;   /* calculados a cada quadro */
static char s_jogava[16];                /* o jogo que estava na tela quando a imagem parou */
static double s_sem_vivo_ms;             /* quando ela parou */
static int s_queda;                      /* a imagem parou no meio do jogo: 0 nao, 1 esperando, 2 sem contato, +2 demorando */
static float s_opac;                     /* o painel surge e some devagar */
static int s_vivo, s_ps5;
static float s_solta;                    /* 0..1: a capa do jogo crescendo e virando a imagem */
static double s_mexeu_ms;                /* trocou de pagina: o conteudo entra num clarear curto */
static struct { int t; double ate; } s_recado;   /* uma frase embaixo do menu, por alguns segundos */
static void recado(int t) { s_recado.t = t; s_recado.ate = agora_ms() + 5000; }
static int recado_vivo(void) { return s_recado.t && agora_ms() < s_recado.ate; }
/* -- ligar o NexoVR no PS5 e atualizar (atualizar.c faz; aqui e quando pode) -------------- */
static struct {
    int janela;              /* 1 "tem jogo aberto?", 2 digitar o IP, 3 close the game? */
    double envia_ms;         /* hora marcada para enviar ao PS5 (0 = nada marcado) */
    double limpo_ms;         /* desde quando o PS5 diz que nao ha jogo aberto (0 = ha, ou nao se sabe) */
    double ligando_ms;       /* enviado: esperando o PS5 ligar para ca */
    int atualiza;            /* o envio marcado troca uma versao que ja esta rodando */
    char ip[16];
} U;
static void marcar_envio(int atualiza, int espera_ms)
{
    U.janela = 0;
    U.atualiza = atualiza;
    U.envia_ms = agora_ms() + espera_ms;
    if (U.envia_ms <= 0) U.envia_ms = 1;
}
/* a versao do PS5 e mais velha que a que vem neste app */
static int ps5_velho(void) { return biblio_ligada() && atu_mais_nova(APP_VERSAO, g_bib.versao_ps5); }
static int app_velho(void) { return atomic_load(&g_atu.conferiu) && atu_mais_nova(g_atu.nova, APP_VERSAO); }
static void ligar_quadro(double agora, const char *no_ps5, int menu_aberto)
{
    const int bib = biblio_ligada(), jogo = no_ps5[0] != 0;
    if (!bib || jogo) U.limpo_ms = 0;
    else if (U.limpo_ms <= 0) U.limpo_ms = agora;
    atomic_store(&g_atu.procura, menu_aberto && M.aba == 0 && !bib && !s_ps5 && !s_vivo);
    const int dig = atomic_load(&g_atu.ip_digitado);
    if (dig >= 2) {
        atomic_store(&g_atu.ip_digitado, 0);
        if (dig == 2) U.janela = 0;
        else recado(T_IP_NAO);
    }
    if (U.janela == 3 ? !jogo || !bib : bib && !U.atualiza) U.janela = 0;
    if (bib && !U.atualiza) U.envia_ms = 0;   /* ele ligou sozinho: nao ha o que enviar */
    if (U.envia_ms > 0 && U.atualiza && (jogo || !bib)) {
        U.envia_ms = 0;
        if (jogo) recado(T_FECHE_ATU);
    }
    if (U.envia_ms > 0 && agora >= U.envia_ms) {
        U.envia_ms = 0;
        U.ligando_ms = agora;
        atu_enviar();
    }
    if (U.ligando_ms > 0) {
        const int e = atomic_load(&g_atu.envio);
        char v[16];
        pthread_mutex_lock(&g_bib.trava);
        memcpy(v, g_bib.versao_ps5, 16);
        pthread_mutex_unlock(&g_bib.trava);
        const int pronto = e == 2 && bib && !strcmp(v, APP_VERSAO);
        if (pronto || e == 3 || agora - U.ligando_ms > 45000) {
            recado(pronto ? T_LIGOU : T_LIGOU_NAO);
            if (pronto) som_bip(3);
            else atomic_store(&g_atu.ps5, 0);   /* procura de novo */
            U.ligando_ms = 0;
            U.atualiza = 0;
            if (e != 1) atomic_store(&g_atu.envio, 0);
        }
    } else if (atomic_load(&g_atu.envio) >= 2) atomic_store(&g_atu.envio, 0);
    const int b = atomic_load(&g_atu.baixa);
    if (b >= 300) {
        if (b == 300) recado(T_BAIXAR_NAO);
        atomic_store(&g_atu.baixa, -1);
    }
    /* a pessoa pediu para atualizar, o app ja voltou novo: agora o PS5, com o mesmo cuidado */
    static int continuar = -1;
    if (continuar < 0) continuar = atu_continuar();
    if (continuar && bib && !jogo && ps5_velho()) { continuar = 0; marcar_envio(1, atu_falta_ms(agora, U.limpo_ms)); }
}

/* -- o relato: 1 escrevendo, 2 enviando, 3 enviado -------------------------------------- */
static struct { int janela, folha, mudou; char texto[RELATO_MAX + 1], jogo[16]; } R;   /* folha: 0 letras, 1 numeros, 2 acentos */
static const char *const TECLAS[3][3][10] = {
    {{"q", "w", "e", "r", "t", "y", "u", "i", "o", "p"}, {"a", "s", "d", "f", "g", "h", "j", "k", "l", "ç"},
     {"z", "x", "c", "v", "b", "n", "m", ",", "."}},
    {{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"}, {"-", "/", ":", ";", "(", ")", "+", "%", "\"", "'"},
     {"?", "!", "=", "*", "#", "@", "_", ",", "."}},
    {{"á", "é", "í", "ó", "ú", "â", "ê", "ô", "ã", "õ"}, {"à", "ü", "ñ", "ä", "ö", "è", "ì", "ò", "ù", "ç"},
     {"ï", "ë", "î", "û", "ÿ", "ß", "¿", "¡", "."}},
};
static void relato_quadro(const char *no_ps5)
{
    if (no_ps5[0]) snprintf(R.jogo, sizeof R.jogo, "%s", no_ps5);   /* o ultimo aberto: se ele caiu, e dele que se fala */
    if (R.janela != 2) return;
    const int e = atomic_load(&g_relato.estado);
    if (e == 2) { R.janela = 3; R.texto[0] = 0; som_bip(3); }
    else if (e == 3) { R.janela = 1; recado(T_RELATAR_OK); }
    R.mudou++;
}

static float s_anim[4];                  /* a barrinha animada do carregando (unidades do desenho) */
typedef struct {   /* tudo que muda o desenho: se igual ao anterior, nao redesenha */
    int aba, sec, pagina, lembrete, ht, ha, hb, barra, vivo, ps5, bib, n, est, ambiente, pt_, modo, carregando, sem_imagem;
    int meta, queda, teste, novo, recado, ajustes, tv, bateria, cabo;
    uint32_t lista, res, fundo;
    char aberto[16], abrindo[16], espera[16], ip[96], ip5[48];
    ajustes_t aj;
    int stat[8], hist;
    int atu[8];
    int rel[3];
    char digitos[16];
} retrato_t;
static retrato_t s_antes;
static int s_forcar = 1, s_tem_tela, s_pass_ok;
static int s_teste_antes;
static char s_ip[96], s_ip5[48];
static unsigned s_tex, s_tex_hud;
static struct { char id[16]; void *img; } s_capas[64];
static int s_ncapas;

static void *capa(const jogo_t *j)
{
    for (int i = 0; i < s_ncapas; i++)
        if (!strcmp(s_capas[i].id, j->id)) return s_capas[i].img;
    if (s_ncapas >= 64 || !j->png) return NULL;
    void *img = tela_abrir_png(j->png, j->npng);
    snprintf(s_capas[s_ncapas].id, 16, "%s", j->id);
    s_capas[s_ncapas++].img = img;
    return img;
}

/* a Tela do PS5 pede outra captura ao console: so sem nenhum jogo de VR aberto, para nao pesar no jogo */
static int tv_pode(void)
{
    if (s_vivo || s_queda) return 0;
    int vr = 0;
    pthread_mutex_lock(&g_bib.trava);
    for (int i = 0; s_jogo[0] && i < g_bib.n; i++) vr |= !strcmp(g_bib.jogos[i].id, s_jogo);
    pthread_mutex_unlock(&g_bib.trava);
    return !vr;
}

static int hover(int tipo, int a, int b) { return M.hover_tipo == tipo && M.hover_a == a && M.hover_b == b; }

/* -- pecas -------------------------------------------------------------------------------- */
static void simbolo(float x, float y, float w)
{
    const float h = w * 0.57f;
    tela_retangulo(x, y, w, h, h * 0.40f, C_BRANCO);
    const float ro = w * 0.155f, cy = y + h / 2;
    for (int s = -1; s <= 1; s += 2) {
        const float cx = x + w / 2 + s * 0.235f * w;
        tela_circulo(cx, cy, ro, C_MARINHO, 0);
        tela_circulo(cx - s * 0.45f * ro, cy, w * 0.045f, C_VI, 0);
    }
}

static void botao(float x, float y, float w, float h, const char *t, int cheio, int tipo, int a)   /* cheio: 1 violeta, 0 discreto, 2 sobre um cartao */
{
    const int hv = hover(tipo, a, 0);
    tela_retangulo(x, y, w, h, 12, cheio == 1 ? C_VI : hv ? 0xff3e4556u : cheio ? 0xff333947u : C_LINHA);
    if (hv && cheio == 1) tela_contorno(x, y, w, h, 12, 3, C_BRANCO);
    tela_texto(t, x + w / 2, y + h / 2 + 9, 26, 2, C_BRANCO, 1);
    alvo(x, y, w, h, tipo, a, 0);
}

static void cadeado(float cx, float cy, uint32_t c)
{
    tela_circulo(cx, cy - 2.5f, 4, c, 2);
    tela_retangulo(cx - 7, cy - 1.5f, 14, 10, 2.5f, c);
}
/* o caminho em uso: um plugue de cabo, ou as ondas do Wi-Fi (nivel: quantas acesas, 0..3) */
static void icone_caminho(float cx, float cy, int cabo, int nivel, uint32_t c)
{
    if (cabo) {
        tela_retangulo(cx - 6, cy - 12, 12, 9, 2, c);
        tela_retangulo(cx - 9, cy - 3, 18, 13, 3, c);
        tela_linha(cx, cy + 10, cx, cy + 16, 3, c);
        return;
    }
    tela_circulo(cx, cy + 11, 3, nivel > 0 ? c : C_MUTE, 0);
    for (int k = 1; k < 3; k++) {
        const float r = 5.0f + 7.0f * (float)k;
        for (int i = 0; i < 6; i++) {
            const float a = -2.36f + 0.262f * (float)i, b = a + 0.262f;
            tela_linha(cx + r * cosf(a), cy + 11 + r * sinf(a), cx + r * cosf(b), cy + 11 + r * sinf(b), 3, nivel > k ? c : 0xff4a515eu);
        }
    }
}
static int bateria(void) { const int b = atomic_load(&g_bateria); return b < 0 ? -1 : b % 1000; }
static int carregando(void) { return atomic_load(&g_bateria) >= 1000; }

static void icone(int tipo, float cx, float cy, uint32_t c)
{
    const float g = 2.6f;
    if (tipo == 0) {   /* jogar */
        tela_linha(cx - 7, cy - 10, cx - 7, cy + 10, g, c);
        tela_linha(cx - 7, cy - 10, cx + 10, cy, g, c);
        tela_linha(cx - 7, cy + 10, cx + 10, cy, g, c);
    } else if (tipo == 1) {   /* tela */
        tela_contorno(cx - 14, cy - 11, 28, 18, 3, g, c);
        tela_linha(cx - 7, cy + 12, cx + 7, cy + 12, g, c);
    } else if (tipo == 2) {   /* centro */
        tela_circulo(cx, cy, 8.5f, c, g);
        tela_linha(cx, cy - 14, cx, cy - 6, g, c);
        tela_linha(cx, cy + 6, cx, cy + 14, g, c);
        tela_linha(cx - 14, cy, cx - 6, cy, g, c);
        tela_linha(cx + 6, cy, cx + 14, cy, g, c);
    } else if (tipo == 4) {   /* formato do menu: curvo (um arco) ou plano (uma reta) */
        if (g_aj.plano) tela_linha(cx - 14, cy, cx + 14, cy, g, c);
        else {
            tela_linha(cx - 14, cy - 6, cx - 7, cy + 2, g, c);
            tela_linha(cx - 7, cy + 2, cx + 7, cy + 2, g, c);
            tela_linha(cx + 7, cy + 2, cx + 14, cy - 6, g, c);
        }
        tela_linha(cx - 14, cy + 9, cx + 14, cy + 9, 1.4f, c);
    } else if (tipo == 5) {   /* trocar de jogo: duas setas */
        tela_linha(cx - 12, cy - 6, cx + 12, cy - 6, g, c);
        tela_linha(cx + 12, cy - 6, cx + 6, cy - 12, g, c);
        tela_linha(cx + 12, cy + 6, cx - 12, cy + 6, g, c);
        tela_linha(cx - 12, cy + 6, cx - 6, cy + 12, g, c);
    } else if (tipo == 6) {   /* ajustes: dois controles deslizantes */
        tela_linha(cx - 9, cy - 5, cx, cy - 5, g, c);
        tela_linha(cx + 6, cy - 5, cx + 9, cy - 5, g, c);
        tela_linha(cx - 9, cy + 5, cx - 6, cy + 5, g, c);
        tela_linha(cx, cy + 5, cx + 9, cy + 5, g, c);
        tela_circulo(cx + 3, cy - 5, 3, c, g);
        tela_circulo(cx - 3, cy + 5, 3, c, g);
    } else if (tipo == 9) {   /* close: an x */
        tela_linha(cx - 8, cy - 8, cx + 8, cy + 8, g, c);
        tela_linha(cx - 8, cy + 8, cx + 8, cy - 8, g, c);
    } else if (tipo == 7) {   /* menu: tres linhas */
        for (int i = -1; i < 2; i++) tela_linha(cx - 9, cy + 6 * (float)i, cx + 9, cy + 6 * (float)i, g, c);
    } else if (tipo == 8) {   /* som */
        const float p[12] = {cx - 11, cy - 3, cx - 7, cy - 3, cx - 1, cy - 8, cx - 1, cy + 8, cx - 7, cy + 3, cx - 11, cy + 3};
        tela_poligono(p, 6, c, 2.2f);
        for (int k = 0; k < 2; k++)
            for (int i = 0; i < 4; i++) {
                const float r = 5 + 5 * (float)k, a = -0.8f + 0.4f * (float)i, b = a + 0.4f;
                tela_linha(cx + 0.5f + r * cosf(a), cy + r * sinf(a), cx + 0.5f + r * cosf(b), cy + r * sinf(b), 2.2f, c);
            }
    } else {   /* ambiente */
        tela_contorno(cx - 14, cy - 11, 28, 22, 3, g, c);
        tela_linha(cx - 10, cy + 7, cx - 3, cy - 1, g, c);
        tela_linha(cx - 3, cy - 1, cx + 2, cy + 4, g, c);
        tela_linha(cx + 1, cy + 3, cx + 5, cy - 2, g, c);
        tela_linha(cx + 5, cy - 2, cx + 10, cy + 7, g, c);
        tela_circulo(cx + 6, cy - 5, 2.2f, c, 0);
    }
}

static void cortar_nome(char *nome, float tam, int peso, float cabe);
static void barra(void)
{
    const char *nomes[5] = {T(T_B_JOGO), M.modo == MODO_TV ? T(T_FECHAR_TELA) : T(T_B_TELA), T(T_B_CENTRO), T(T_B_AMBIENTE), ""};
    char amb[64], forma[64];
    snprintf(amb, sizeof amb, "%s: %s", T(T_B_AMBIENTE), g_aj.ambiente ? T(T_QUARTO) : T(T_ESCURO));
    snprintf(forma, sizeof forma, "%s: %s", T(T_B_FORMA), g_aj.plano ? T(T_PLANO) : T(T_CURVO));
    nomes[3] = amb;
    nomes[4] = forma;
    const int ativo[5] = {s_vivo, tv_pode(), 1, s_pass_ok && !s_vivo, 1};
    static const int qual_icone[5] = {0, 1, 2, 3, 4};
    float w[5], total = 0;
    for (int i = 0; i < 5; i++) {
        w[i] = M.barra_aberta ? 74 + tela_medir(nomes[i], 22, 2) + 22 : 74;
        total += w[i];
    }
    float x = (LW - total) / 2;
    tela_retangulo(x, BARRA_Y, total, BARRA_H, 16, C_PAINEL);
    alvo(x, BARRA_Y, total, BARRA_H, A_BARRA_AREA, 0, 0);
    {   /* a alca: segurar o gatilho nela leva o painel junto com o controle */
        const int hv = hover(A_PEGAR, 0, 0);
        tela_retangulo(LW / 2 - (hv ? 120 : 100), PEGA_Y, hv ? 240 : 200, 14, 7, hv ? C_BRANCO : 0xff6a7280u);
        alvo(LW / 2 - 150, PEGA_Y - 12, 300, 44, A_PEGAR, 0, 0);
    }
    for (int i = 0; i < 5; i++) {
        if (i) tela_linha(x, BARRA_Y + 18, x, BARRA_Y + BARRA_H - 18, 1.5f, C_LINHA);
        if (hover(A_BARRA, i, 0) && ativo[i]) tela_retangulo(x + 6, BARRA_Y + 6, w[i] - 12, BARRA_H - 12, 11, C_BOTAO);
        const uint32_t c = !ativo[i] ? 0xff4a515eu : i == 0 || (i == 1 && M.modo == MODO_TV) ? C_VI : C_BRANCO;
        icone(qual_icone[i], x + 37, BARRA_Y + BARRA_H / 2, c);
        if (M.barra_aberta) tela_texto(nomes[i], x + 66, BARRA_Y + BARRA_H / 2 + 8, 22, 2, ativo[i] ? C_BRANCO : C_MUTE, 0);
        alvo(x, BARRA_Y, w[i], BARRA_H, A_BARRA, i, 0);
        x += w[i];
    }
}

static void cortar_nome(char *nome, float tam, int peso, float cabe)
{
    while (tela_medir(nome, tam, peso) > cabe && strlen(nome) > 4) strcpy(nome + strlen(nome) - 4, "...");
}

/* -- as abas ------------------------------------------------------------------------------ */
/* texto pelo topo da letra (como nos desenhos aprovados), ou centrado numa faixa de altura h */
static float txt(const char *t, float x, float topo, float tam, int peso, uint32_t c, int al) { return tela_texto(t, x, topo + 0.927f * tam, tam, peso, c, al); }
static float txt_meio(const char *t, float x, float topo, float h, float tam, int peso, uint32_t c, int al) { return tela_texto(t, x, topo + h / 2 + 0.342f * tam, tam, peso, c, al); }

/* -- a conexao ao vivo: um valor por segundo, o ultimo minuto ------------------ */
#define N_HIST 60
static struct { float mbps, ms, fps; int perdidos; } s_hist[N_HIST];
static int s_nhist;          /* quantos ja entraram, desde que a imagem comecou */
static void historico(double agora, int vivo)
{
    static double antes;
    static uint32_t b0, m0, s0, n0, p0;
    if (!vivo) { antes = 0; return; }
    if (antes > 0 && agora - antes < 1000) return;
    const uint32_t b = atomic_load(&g_med.t_bytes), m = atomic_load(&g_med.t_mostrados), so = atomic_load(&g_med.t_atraso), n = atomic_load(&g_med.t_natraso),
                   p = atomic_load(&g_med.t_perdidos);
    if (antes <= 0) s_nhist = 0;
    else {
        const float seg = (float)(agora - antes) / 1000.0f;
        const int k = s_nhist++ % N_HIST;
        s_hist[k].mbps = (float)(b - b0) * 8e-6f / seg;
        s_hist[k].fps = (float)(m - m0) / seg;
        s_hist[k].ms = n != n0 ? (float)(so - s0) / 10.0f / (float)(n - n0) : 0;
        s_hist[k].perdidos = (int)(p - p0);
    }
    antes = agora;
    b0 = b; m0 = m; s0 = so; n0 = n; p0 = p;
}
/* media dos ultimos 3 s, para os numeros nao pularem; os perdidos sao do ultimo minuto. 0 = ainda nao ha medida */
static int ao_vivo(float *mbps, float *ms, float *fps, int *perdidos)
{
    const int n = s_nhist < N_HIST ? s_nhist : N_HIST, m = n < 3 ? n : 3;
    *mbps = *ms = *fps = 0;
    *perdidos = 0;
    for (int i = 0; i < m; i++) {
        const int k = (s_nhist - 1 - i) % N_HIST;
        *mbps += s_hist[k].mbps / (float)m;
        *ms += s_hist[k].ms / (float)m;
        *fps += s_hist[k].fps / (float)m;
    }
    for (int i = 0; i < n; i++) *perdidos += s_hist[i].perdidos;
    return m;
}

static void numero(float x, float topo, const char *nome, const char *v)
{
    txt(nome, x, topo, 20, 1, C_SUAVE, 0);
    txt(v, x, topo + 27, 29, 2, C_BRANCO, 0);
}
static void linha_info(float x, float w, float y, float h, float tam, const char *nome, const char *v, const char *fim, int ultima)
{
    txt_meio(nome, x, y, h, tam, 1, C_SUAVE, 0);
    txt_meio(v, x + 240, y, h, tam, 2, C_BRANCO, 0);
    if (fim) txt_meio(fim, x + w, y, h, tam, 1, C_MUTE, 2);
    if (!ultima) tela_linha(x, y + h, x + w, y + h, 1.5f, C_LINHA);
}
static void texto_jogos(char *o, size_t n)
{
    pthread_mutex_lock(&g_bib.trava);
    const int k = g_bib.n < 0 ? -g_bib.n - 1 : g_bib.n;
    pthread_mutex_unlock(&g_bib.trava);
    snprintf(o, n, T(k == 1 ? T_1_JOGO : T_N_JOGOS), k);
}
static void texto_ps5(char *o, size_t n) { snprintf(o, n, g_bib.versao_ps5[0] ? "NexoVR %s" : "NexoVR", g_bib.versao_ps5); }

static void conexao_ao_vivo(const char *id, const char *nome_jogo)
{
    int arte = 0;
    pthread_mutex_lock(&g_bib.trava);
    if (g_bib.fundo_img && !strcmp(g_bib.fundo_id, id)) { tela_imagem_cobrir(g_bib.fundo_img, 0, 126, LW, 330, 0, 255); arte = 1; }
    pthread_mutex_unlock(&g_bib.trava);
    if (arte) {   /* some no painel: pela esquerda, para as letras, e por baixo */
        tela_degrade(0, 126, LW * 0.75f, 330, 0, 0xee161920u, 0x00161920u);
        tela_degrade(0, 274, LW, 183, 1, 0x00161920u, 0xff161920u);
    }
    char l[160], v[4][40];
    snprintf(l, sizeof l, "%s", nome_jogo[0] ? nome_jogo : "PS5");
    cortar_nome(l, 38, 2, 1000);
    txt(l, 56, 302, 38, 2, C_BRANCO, 0);
    float b, d, q;
    int per;
    const int tem = ao_vivo(&b, &d, &q, &per), nome_t[4] = {T_N_RECEBENDO, T_N_ATRASO, T_N_QUADROS, T_PERDIDOS};
    snprintf(v[0], 40, "%.0f Mbps", (double)b);
    snprintf(v[1], 40, "%.0f ms", (double)d);
    snprintf(v[2], 40, "%.0f fps", (double)q);
    snprintf(v[3], 40, "%d", per);
    static const float nx[4] = {56, 246, 396, 546};
    for (int i = 0; i < 4; i++) numero(nx[i], 362, T(nome_t[i]), tem ? v[i] : "-");

    const int cabo = rede_no_cabo();
    char olho[48], hz[24], ps5[40], jogos[32];
    linha_info(56, 800, 470, 58, 24, T(T_LIGACAO), T(cabo ? T_CABO : T_WIFI), cabo ? s_ip[0] ? T(T_WIFI_RES) : NULL : T(T_SEM_CABO), 0);
    snprintf(l, sizeof l, "%d Mbps", video_kbps() / 1000);
    linha_info(56, 800, 528, 58, 24, T(T_BITRATE), l, T(g_aj.qual ? T_MANUAL : T_AUTOM), 0);
    snprintf(l, sizeof l, "%d x %d", video_largura(), video_altura());
    linha_info(56, 800, 586, 58, 24, T(T_IMAGEM), l, video_e_hevc() ? "HEVC" : "H.264", 0);
    if (g_info.w) snprintf(olho, sizeof olho, T(T_POR_OLHO_V), g_info.w, g_info.h);
    else snprintf(olho, sizeof olho, "-");
    snprintf(hz, sizeof hz, "%.0f Hz", (double)g_stat[3]);
    linha_info(56, 800, 644, 58, 24, g_modelo.nome, olho, hz, 0);
    texto_ps5(ps5, sizeof ps5);
    texto_jogos(jogos, sizeof jogos);
    linha_info(56, 800, 702, 58, 24, "PS5", ps5, jogos, 1);
    botao(924, 488, 340, 68, T(T_B_JOGO), 1, A_BARRA, 0);
    botao(924, 570, 340, 68, T(T_TROCAR), 0, A_ABRIR_BIB, 0);
    if (biblio_ligada() && g_bib.aberto[0]) botao(924, 652, 340, 68, T(T_CLOSE_GAME), 0, A_CLOSE_GAME, 0);
}

/* o botao pequeno no fim de uma linha da lista */
static void botao_linha(float topo, const char *t, int tipo)
{
    const float w = tela_medir(t, 23, 2) + 34;
    tela_retangulo(1232 - w, topo + 9, w, 48, 10, C_VI);
    if (hover(tipo, 0, 0)) tela_contorno(1232 - w, topo + 9, w, 48, 10, 2.5f, C_BRANCO);
    txt_meio(t, 1232 - w / 2, topo + 9, 48, 23, 2, C_BRANCO, 1);
    alvo(1232 - w, topo + 4, w, 58, tipo, 0, 0);
}
/* o andamento da versao nova do app, no fim da linha; 0 = nada em andamento */
static int texto_baixa(char *o, size_t n)
{
    const int b = atomic_load(&g_atu.baixa);
    if (b < 0 || b >= 300) return 0;
    if (b == 200) snprintf(o, n, "%s", T(T_CONFIRME));
    else snprintf(o, n, T(T_BAIXANDO), b);
    return 1;
}
/* "Versao nova": um botao so, para o app e para o PS5. 0 = tudo em dia */
static int linha_nova(int jogo)
{
    const int app = app_velho();
    if (!app && !ps5_velho()) return 0;
    char v[40], fim[48] = "";
    snprintf(v, sizeof v, "NexoVR %s", app ? g_atu.nova : APP_VERSAO);
    if (!texto_baixa(fim, sizeof fim) && jogo) snprintf(fim, sizeof fim, "%s", T(T_FECHE_ATU));
    linha_info(88, 1144, 530, 66, 25, T(T_NOVA), v, fim[0] ? fim : NULL, 0);
    if (!fim[0]) botao_linha(530, T(T_B_ATU), A_NOVA);
    return 1;
}
/* o PS5 esta na rede, mas sem o NexoVR; ou o envio marcado e em andamento */
static void conexao_ligar(int bib)
{
    char l[64];
    const int espera = U.envia_ms > 0, indo = U.ligando_ms > 0;
    const double falta = espera ? U.envia_ms - agora_ms() : 0;
    if (espera) snprintf(l, sizeof l, T(T_LIGANDO_EM), falta > 0 ? (int)(falta / 1000.0 + 0.999) : 0);
    else snprintf(l, sizeof l, "%s", T(indo ? T_LIGANDO5 : T_ACHOU5));
    tela_circulo(98, 229, 10, C_VI, 0);
    txt(l, 126, 203, 42, 2, C_BRANCO, 0);
    txt(T(espera ? T_UM_MIN : indo ? T_LIGANDO5B : T_FALTA_LIGAR), 88, 272, 25, 1, C_SUAVE, 0);
    if (espera) {
        txt(T(T_NAO_ABRA), 88, 312, 25, 1, C_SUAVE, 0);
        botao(892, 352, 340, 68, T(T_B_CANCELAR), 2, A_CANCELAR, 0);
        const float f = (float)(1.0 - falta / DESCANSO_MS);
        tela_retangulo(88, 455, 1144, 4, 2, 0xff333947u);
        if (f > 0.01f) tela_retangulo(88, 455, 1144 * (f > 1 ? 1 : f), 4, 2, C_VI);
    } else if (indo) { s_anim[0] = 88; s_anim[1] = 455; s_anim[2] = 1144; s_anim[3] = 4; }
    else {
        botao(892, 312, 340, 68, T(T_B_LIGAR), 1, A_LIGAR, 0);
        botao(892, 394, 340, 68, T(T_B_IP), 2, A_DIGITAR, 0);
    }
    linha_info(88, 1144, 530, 66, 25, "PS5", "NexoVR " APP_VERSAO, T(espera || indo ? T_ESPERANDO : T_DESL), 0);
    const int velho = app_velho();
    char fim[48] = "";
    const int baixa = texto_baixa(fim, sizeof fim), oferece = velho && !baixa && !espera && !indo;
    if (!baixa && atomic_load(&g_atu.conferiu) && !velho) snprintf(fim, sizeof fim, "%s", T(T_NOVISSIMA));
    snprintf(l, sizeof l, "NexoVR %s", oferece || baixa ? g_atu.nova : APP_VERSAO);
    linha_info(88, 1144, 596, 66, 25, g_modelo.nome, l, fim[0] ? fim : NULL, 0);
    if (oferece) botao_linha(596, T(T_B_ATU), A_NOVA);
    linha_info(88, 1144, 662, 66, 25, T(T_LIGACAO), T(bib && rede_no_cabo() ? T_CABO : T_WIFI), T(T_PRONTO), 1);
}
static void nome_do_jogo(const char *id, char *o, size_t n)
{
    snprintf(o, n, "%s", id[0] ? id : T(T_REL_NENHUM));
    pthread_mutex_lock(&g_bib.trava);
    for (int i = 0; id[0] && i < g_bib.n; i++) if (!strcmp(g_bib.jogos[i].id, id)) snprintf(o, n, "%s", g_bib.jogos[i].nome);
    pthread_mutex_unlock(&g_bib.trava);
}
/* o texto quebrado em linhas de ate larg; mostra as ultimas 3, com o cursor no fim */
static void texto_quebrado(const char *t, float x, float y, float larg)
{
    char l[3][RELATO_MAX * 2 + 2] = {{0}};
    int k = 0;
    for (const char *p = t; *p;) {
        size_t n = strcspn(p, " ");
        n += p[n] == ' ';
        char s[sizeof l[0]];
        snprintf(s, sizeof s, "%s%.*s", l[k % 3], (int)n, p);
        if (tela_medir(s, 26, 1) <= larg) { memcpy(l[k % 3], s, strlen(s) + 1); p += n; continue; }
        if (l[k % 3][0]) { l[++k % 3][0] = 0; continue; }
        do {                                  /* uma palavra maior que a linha: corta entre letras */
            n--;
            while (n > 1 && ((unsigned char)p[n] & 0xc0) == 0x80) n--;
            snprintf(s, sizeof s, "%.*s", (int)n, p);
        } while (n > 1 && tela_medir(s, 26, 1) > larg);
        memcpy(l[k % 3], s, strlen(s) + 1);
        p += n;
        l[++k % 3][0] = 0;
    }
    const int de = k > 2 ? k - 2 : 0;
    float fim = 0;
    for (int i = de; i <= k; i++) fim = txt_meio(l[i % 3], x, y + 36 * (float)(i - de), 36, 26, 1, C_BRANCO, 0);
    tela_retangulo(x + fim + 2, y + 36 * (float)(k - de) + 4, 2, 28, 1, C_VI);
}
static void tecla(float x, float y, float w, const char *t, int n)
{
    tela_retangulo(x, y, w, 58, 12, hover(A_LETRA, n, 0) ? 0xff3e4556u : C_LINHA);
    if (t) txt_meio(t, x + w / 2, y, 58, 26, 1, C_BRANCO, 1);
    else {
        const float s[10] = {x + 27, y + 29, x + 36, y + 19, x + 58, y + 19, x + 58, y + 39, x + 36, y + 39};
        tela_poligono(s, 5, C_BRANCO, 2);
        tela_linha(x + 41, y + 24, x + 51, y + 34, 2, C_BRANCO);
        tela_linha(x + 51, y + 24, x + 41, y + 34, 2, C_BRANCO);
    }
    alvo(x - 4, y - 4, w + 8, 66, A_LETRA, n, 0);
}
static void janela_relato(void)
{
    char l[180], jogo[128];
    const int foi = R.janela == 3;
    const float x = foi ? 330 : 160, y = foi ? 200 : 36, w = foi ? 660 : 1000, h = foi ? 290 : 690;
    tela_retangulo(0, 0, LW, PH, 28, 0xaa08090cu);
    tela_retangulo(x, y, w, h, 16, C_PAINEL);
    tela_contorno(x, y, w, h, 16, 1.5f, C_LINHA);
    s_nalvos = 0;                       /* so a janela responde; clicar fora nao fecha, para nao perder o texto */
    alvo(0, 0, LW, PH, A_NADA, 0, 0);
    if (foi) {
        txt(T(T_REL_FOI), 378, 240, 34, 2, C_BRANCO, 0);
        snprintf(l, sizeof l, T(T_REL_COD), g_relato.codigo);
        txt(l, 378, 304, 24, 1, C_SUAVE, 0);
        botao(378, 386, 270, 64, T(T_REL_OK), 1, A_REL, 0);
        return;
    }
    nome_do_jogo(R.jogo, jogo, sizeof jogo);
    snprintf(l, sizeof l, T(T_REL_JOGO), jogo);
    txt(T(T_RELATAR), 208, 68, 34, 2, C_BRANCO, 0);
    txt(l, 208, 122, 24, 1, C_SUAVE, 0);
    tela_retangulo(208, 168, 902, 138, 12, C_BOTAO);
    tela_contorno(208, 168, 902, 138, 12, 2, C_VI);
    if (!R.texto[0]) txt_meio(T(T_REL_DICA), 230, 184, 36, 26, 1, C_MUTE, 0);
    texto_quebrado(R.texto, 230, 184, 856);
    txt(T(T_REL_N1), 208, 336, 21, 1, C_MUTE, 0);
    txt(T(T_REL_N2), 208, 364, 21, 1, C_MUTE, 0);
    if (R.janela == 2) {
        txt_meio(T(T_REL_INDO), 1110, 334, 64, 26, 1, C_SUAVE, 2);
        return;
    }
    botao(692, 334, 200, 64, T(T_B_CANCELAR), 0, A_REL, 0);
    botao(910, 334, 200, 64, T(T_REL_ENVIAR), 1, A_REL, 1);
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 10 - (j == 2); i++) tecla(208 + 91 * (float)i, 420 + 66 * (float)j, 83, TECLAS[R.folha][j][i], j * 10 + i);
    tecla(208 + 91 * 9, 552, 83, NULL, 29);
    tecla(208, 618, 174, R.folha == 1 ? "abc" : "123", 30);
    tecla(390, 618, 538, T(T_REL_ESPACO), 31);
    tecla(936, 618, 174, R.folha == 2 ? "abc" : "á ã ç", 32);
}
static void janela_ligar(void)
{
    const int ip = U.janela == 2;
    const float x = 330, w = 660, y = ip ? 150 : 200, h = ip ? 480 : 320;
    tela_retangulo(0, 0, LW, PH, 28, 0xaa08090cu);
    tela_retangulo(x, y, w, h, 16, C_PAINEL);
    tela_contorno(x, y, w, h, 16, 1.5f, C_LINHA);
    s_nalvos = 0;                       /* com a janela aberta, so ela responde; clicar fora fecha */
    alvo(0, 0, LW, PH, A_FECHAR, 0, 0);
    alvo(x, y, w, h, A_NADA, 0, 0);
    if (U.janela == 3) {
        txt(T(T_CLOSE_ASK), 378, 240, 34, 2, C_BRANCO, 0);
        txt(T(T_CLOSE_SAVE), 378, 304, 24, 1, C_SUAVE, 0);
        botao(378, 416, 270, 64, T(T_B_CANCELAR), 1, A_FECHAR, 0);
        botao(668, 416, 270, 64, T(T_CLOSE_GAME), 0, A_CLOSE_GAME, 1);
        return;
    }
    if (!ip) {
        txt(T(T_TEM_JOGO), 378, 240, 34, 2, C_BRANCO, 0);
        txt(T(T_FECHE1), 378, 304, 24, 1, C_SUAVE, 0);
        txt(T(T_FECHE2), 378, 340, 24, 1, C_SUAVE, 0);
        botao(378, 416, 270, 64, T(T_B_FECHEI), 1, A_PERGUNTA, 0);
        botao(668, 416, 270, 64, T(T_B_NENHUM), 0, A_PERGUNTA, 1);
        return;
    }
    txt(T(T_IP_TIT), 378, 186, 34, 2, C_BRANCO, 0);
    txt(T(T_IP_ONDE), 378, 240, 22, 1, C_SUAVE, 0);
    static const char *const tecla[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", ""};
    for (int i = 0; i < 12; i++) {
        const float tx = 378 + (float)(i % 3) * 106, ty = 316 + (float)(i / 3) * 70;
        tela_retangulo(tx, ty, 98, 62, 12, hover(A_TECLA, i, 0) ? 0xff3e4556u : C_LINHA);
        if (tecla[i][0]) txt_meio(tecla[i], tx + 49, ty, 62, 28, 1, C_BRANCO, 1);
        else {                          /* apagar: a seta com um x */
            const float s[10] = {tx + 34, ty + 31, tx + 43, ty + 21, tx + 65, ty + 21, tx + 65, ty + 41, tx + 43, ty + 41};
            tela_poligono(s, 5, C_BRANCO, 2);
            tela_linha(tx + 48, ty + 26, tx + 58, ty + 36, 2, C_BRANCO);
            tela_linha(tx + 58, ty + 26, tx + 48, ty + 36, 2, C_BRANCO);
        }
        alvo(tx, ty, 98, 62, A_TECLA, i, 0);
    }
    tela_retangulo(716, 316, 226, 62, 10, C_BOTAO);
    tela_contorno(716, 316, 226, 62, 10, 2, C_VI);
    const float fim = 732 + txt_meio(U.ip, 732, 316, 62, 26, 1, C_BRANCO, 0);
    tela_retangulo(fim + 3, 332, 2, 30, 1, C_VI);
    if (atomic_load(&g_atu.ip_digitado) == 1) txt(T(T_ESPERANDO), 716, 400, 22, 1, C_SUAVE, 0);
    botao(716, 456, 226, 64, T(T_B_PROCURAR), 1, A_PROCURAR, 0);
    botao(716, 526, 226, 64, T(T_B_CANCELAR), 0, A_FECHAR, 0);
}

static void aba_conexao(void)
{
    pthread_mutex_lock(&g_bib.trava);
    char aberto[16], nome[128] = "";
    snprintf(aberto, sizeof aberto, "%s", g_bib.aberto);
    for (int i = 0; i < g_bib.n; i++)
        if (aberto[0] && !strcmp(g_bib.jogos[i].id, aberto)) snprintf(nome, sizeof nome, "%s", g_bib.jogos[i].nome);
    pthread_mutex_unlock(&g_bib.trava);
    if (s_vivo) { conexao_ao_vivo(aberto, nome); return; }
    const int bib = biblio_ligada(), ligado = bib || s_ps5, cabo = rede_no_cabo();
    tela_retangulo(48, 164, 1224, 330, 18, C_BOTAO);
    if (U.envia_ms > 0 || U.ligando_ms > 0 || (!ligado && atomic_load(&g_atu.ps5))) { conexao_ligar(bib); return; }
    tela_circulo(98, 229, 10, ligado ? C_VERDE : C_MUTE, 0);
    txt(T(ligado ? T_CONECTADO : T_PROCURANDO), 126, 203, 42, 2, C_BRANCO, 0);
    if (!ligado) {
        txt(T(T_CONECTE), 88, 272, 25, 1, C_SUAVE, 0);
        icone_caminho(96, 370, 1, 3, C_VI);
        txt(T(T_CABO), 118, 352, 27, 2, C_BRANCO, 0);
        txt(T(T_CABO_B), 88, 390, 21, 1, C_SUAVE, 0);
        icone_caminho(395, 366, 0, 3, C_VI);
        txt(T(T_WIFI), 424, 352, 27, 2, C_BRANCO, 0);
        txt(T(T_WIFI_B), 380, 390, 21, 1, C_SUAVE, 0);
        botao(892, 230, 340, 68, T(T_B_IP), 2, A_DIGITAR, 0);
        s_anim[0] = 88; s_anim[1] = 455; s_anim[2] = 1144; s_anim[3] = 4;   /* procurando: a linha anda no shader */
        const int aj[3] = {T_AJ1, T_AJ2, T_AJ3};
        for (int i = 0; i < 3; i++) txt(T(aj[i]), 88, 540 + 38 * (float)i, 21, 0, C_MUTE, 0);
        return;
    }
    char l[200];
    icone_caminho(97, 285, cabo, 3, C_VI);
    snprintf(l, sizeof l, "%s", T(cabo ? T_CABO : T_WIFI));
    if (aberto[0]) snprintf(l + strlen(l), sizeof l - strlen(l), "  ·  %s: %s", T(T_ABERTO_PS5), nome[0] ? nome : aberto);
    cortar_nome(l, 25, 1, 740);
    txt(l, cabo ? 118 : 124, 272, 25, 1, C_SUAVE, 0);
    char v[48];
    if (g_teste.estado == 2) snprintf(v, sizeof v, "%.0f Mbps", (double)g_teste.mbps);
    else snprintf(v, sizeof v, "-");
    numero(88, 386, T(T_VELOC), v);
    if (bateria() >= 0) snprintf(v, sizeof v, "%d%%", bateria());
    else snprintf(v, sizeof v, "-");
    numero(290, 386, T(T_BATERIA_C), v);
    snprintf(v, sizeof v, "%d", g_bib.n < 0 ? -g_bib.n - 1 : g_bib.n);
    numero(440, 386, T(T_JOGOS), v);
    if (g_teste.estado == 1) { s_anim[0] = 88; s_anim[1] = 474; s_anim[2] = 1144; s_anim[3] = 4; }
    botao(892, 312, 340, 68, T(T_ABRIR_BIB), 1, A_ABRIR_BIB, 0);
    if (bib) botao(892, 394, 340, 68, T(g_teste.estado == 1 ? T_TESTANDO : T_TESTAR), 2, A_TESTAR, 0);

    char ps5[40];
    texto_ps5(ps5, sizeof ps5);
    const int novo = g_bib.app_novo > APP_CODIGO && biblio_no_cabo();
    const int nova = linha_nova(aberto[0] != 0);   /* a da pagina do projeto vem primeiro; sem ela, a que o PS5 trouxer */
    if (!nova) linha_info(88, 1144, 530, 66, 25, "PS5", ps5, novo ? NULL : T(bib ? T_ATIVO : T_NAO_ACHOU), 0);
    if (novo && !nova) {   /* o PS5 traz uma versao mais nova deste app */
        const float w = tela_medir(T(T_ATUALIZAR), 23, 2) + 34;
        tela_retangulo(1232 - w, 539, w, 48, 10, C_VI);
        if (hover(A_ATUALIZAR, 0, 0)) tela_contorno(1232 - w, 539, w, 48, 10, 2.5f, C_BRANCO);
        txt_meio(T(T_ATUALIZAR), 1232 - w / 2, 539, 48, 23, 2, C_BRANCO, 1);
        alvo(1232 - w, 534, w, 58, A_ATUALIZAR, 0, 0);
    }
    snprintf(l, sizeof l, T(T_POR_OLHO_V), g_info.w, g_info.h);
    snprintf(v, sizeof v, "%.0f Hz", (double)g_stat[3]);
    linha_info(88, 1144, 596, 66, 25, g_modelo.nome, g_info.w ? l : "-", g_stat[3] > 0 ? v : NULL, 0);
    if (cabo) linha_info(88, 1144, 662, 66, 25, T(T_RESERVA), T(T_WIFI), T(s_ip[0] ? T_PRONTO : T_DESL), 1);
    else linha_info(88, 1144, 662, 66, 25, T(T_RESERVA), T(T_CABO), T(T_DESCON), 1);
}

/* a estrela de favorito: contorno quando nao e, cheia quando e */
static void estrela(float cx, float cy, float r, int cheia, int hv)
{
    float p[20];
    for (int i = 0; i < 10; i++) {
        const float a = -1.5708f + (float)i * 0.62832f, k = i & 1 ? r * 0.44f : r;
        p[2 * i] = cx + k * cosf(a);
        p[2 * i + 1] = cy + k * sinf(a);
    }
    tela_poligono(p, 10, cheia ? 0xffffd166u : hv ? C_BRANCO : C_MUTE, cheia ? 0 : 2);
}

/* o canto da biblioteca: quais jogos (cada toque passa ao seguinte), capas ou lista */
static void canto_biblioteca(int lista)
{
    const char *tipos[3] = {T(T_TIPO_TODOS), "PS VR2", "PS VR1"};
    const int tp = g_aj.bib_tipo, ht = hover(A_OPC, 19, (tp + 1) % 3);
    const float w = txt(tipos[tp], LW - 166, 157, 21, 0, ht ? C_BRANCO : C_MUTE, 2);
    alvo(LW - 166 - w - 24, 136, w + 44, 60, A_OPC, 19, (tp + 1) % 3);
    const uint32_t apagado = 0xff3d4450u, cg = hover(A_OPC, 8, 0) ? C_BRANCO : lista ? apagado : C_SUAVE, cl = hover(A_OPC, 8, 1) ? C_BRANCO : lista ? C_SUAVE : apagado;
    for (int i = 0; i < 4; i++) tela_retangulo(1194 + (float)(i & 1) * 12, 160 + (float)(i >> 1) * 12, 8, 8, 2, cg);
    for (int i = 0; i < 3; i++) tela_retangulo(1242, 161 + (float)i * 7.5f, 22, 3, 1.5f, cl);
    alvo(1178, 140, 48, 58, A_OPC, 8, 0);
    alvo(1228, 140, 52, 58, A_OPC, 8, 1);
}

static void aba_biblioteca(void)
{
    const int lista = g_aj.bib_lista == 1, vr1 = g_aj.bib_tipo == 2;
    const float y0 = vr1 ? 330 : lista ? 204 : 212;
    const int por_pagina = lista ? vr1 ? 4 : 6 : vr1 ? 5 : 10;

    pthread_mutex_lock(&g_bib.trava);
    const int todos = g_bib.n < 0 ? -g_bib.n - 1 : g_bib.n, completa = g_bib.completa, est = g_bib.estado;
    char aberto[16];
    snprintf(aberto, sizeof aberto, "%s", g_bib.aberto);
    int ordem[MAX_JOGOS], n = 0;   /* os favoritos primeiro, e o resto de A a Z */
    for (int i = 0; i < todos && i < MAX_JOGOS; i++) {
        if (g_aj.bib_tipo && g_bib.jogos[i].vr1 != vr1) continue;
        const int mi = meta_de(g_bib.jogos[i].id, 0), fi = mi >= 0 && s_meta[mi].fav;
        int k = n++;
        while (k > 0) {
            const int o = ordem[k - 1], mo = meta_de(g_bib.jogos[o].id, 0), fo = mo >= 0 && s_meta[mo].fav;
            if (fo > fi || (fo == fi && strcasecmp(g_bib.jogos[o].nome, g_bib.jogos[i].nome) <= 0)) break;
            ordem[k] = o;
            k--;
        }
        ordem[k] = i;
    }
    const int paginas = n ? (n + por_pagina - 1) / por_pagina : 1;
    if (M.pagina >= paginas) M.pagina = paginas - 1;
    if (M.pagina < 0) M.pagina = 0;
    jogo_t vis[10];
    int qual[10], nvis = 0;
    void *imgs[10] = {0};
    for (int i = M.pagina * por_pagina; i < n && nvis < por_pagina; i++) {
        qual[nvis] = ordem[i];
        vis[nvis] = g_bib.jogos[ordem[i]];
        imgs[nvis] = capa(&vis[nvis]);   /* abre aqui, com a lista travada (o png nao some) */
        nvis++;
    }
    pthread_mutex_unlock(&g_bib.trava);

    if (vr1) {
        txt(T(T_VR1_TITULO), 56, 226, 34, 2, C_BRANCO, 0);
        txt(T(T_VR1_RECADO), 56, 274, 24, 1, C_SUAVE, 0);
    } else if (!n) {
        const char *t = !biblio_ligada() ? T(T_SEM_PS5) : !completa ? T(T_CARREGANDO) : T(T_SEM_JOGOS);
        tela_texto(t, LW / 2, 440, 30, 0, C_SUAVE, 1);
        if (!todos) return;
    }
    canto_biblioteca(lista);
    int apontado = -1;
    for (int i = 0; i < nvis; i++) if (hover(A_JOGO, qual[i], 0) || hover(A_FAV, qual[i], 0)) apontado = i;
    for (int i = 0; i < nvis; i++) {
        const int idx = qual[i], mi = meta_de(vis[i].id, 0), fav = mi >= 0 && s_meta[mi].fav, hv = i == apontado, hf = hover(A_FAV, idx, 0);
        const char *marca = NULL;
        uint32_t c = C_MUTE;
        if (aberto[0] && !strcmp(aberto, vis[i].id)) { marca = T(s_vivo ? T_JOGANDO_AGORA : T_ABERTO_PS5); c = C_VERDE; }
        else if (!strcmp(M.abrindo, vis[i].id) && est == 1) { marca = T(T_ABRINDO); c = C_VI; }
        else if (!strcmp(M.abrindo, vis[i].id) && est == 2) { marca = T(T_NAO_ABRIU); c = C_ERRO; }
        else if (vis[i].vr1) marca = T(T_VR1_MARCA);
        char nome[128];
        snprintf(nome, sizeof nome, "%s", vis[i].nome);
        if (lista) {
            const float y = y0 + (float)i * 90;
            if (hv) tela_retangulo(40, y, 1240, 90, 14, C_BOTAO);
            else if (i + 1 < nvis && i + 1 != apontado) tela_linha(56, y + 89.5f, 1264, y + 89.5f, 1.5f, C_LINHA);
            tela_retangulo(56, y + 9, 72, 72, 9, C_LINHA);
            if (imgs[i]) tela_imagem(imgs[i], 56, y + 9, 72, 72, 9, 255);
            cortar_nome(nome, 27, 2, 740);
            txt(nome, 152, y + 29, 27, hv ? 2 : 1, hv ? C_BRANCO : 0xffd5dae3u, 0);
            if (marca) txt_meio(marca, 1190, y, 90, 21, c == C_MUTE ? 0 : 1, c, 2);
            alvo(40, y, 1240, 90, A_JOGO, idx, 0);
            if (fav || hv) { estrela(1236, y + 45, 15, fav, hf); alvo(1204, y, 72, 90, A_FAV, idx, 0); }
        } else {
            const float x = 56 + (float)(i % 5) * 246, y = y0 + (float)(i / 5) * 266;
            if (hv) tela_contorno(x - 6, y - 6, 236, 236, 20, 4, C_VI);
            tela_retangulo(x, y, 224, 224, 14, C_BOTAO);
            if (imgs[i]) tela_imagem(imgs[i], x, y, 224, 224, 14, 255);
            else { cortar_nome(nome, 21, 1, 200); txt_meio(nome, x + 112, y, 224, 21, 1, C_SUAVE, 1); }
            alvo(x - 8, y - 8, 240, 240, A_JOGO, idx, 0);
            if (marca) {   /* o andamento, numa etiqueta pequena sobre a capa */
                const float w = tela_medir(marca, 18, 2) + 28;
                tela_retangulo(x + 10, y + 180, w, 34, 17, 0xe6101318u);
                txt_meio(marca, x + 10 + w / 2, y + 180, 34, 18, 2, c == C_MUTE ? C_SUAVE : c, 1);
            }
            if (fav || hv) {
                tela_circulo(x + 196, y + 28, 20, 0xc0101318u, 0);
                estrela(x + 196, y + 28, 12, fav, hf);
                alvo(x + 164, y - 4, 64, 64, A_FAV, idx, 0);
            }
        }
    }
    if (paginas > 1) {   /* no alto, a esquerda, tao discreto quanto o canto da direita */
        char p[16];
        snprintf(p, sizeof p, "%d / %d", M.pagina + 1, paginas);
        for (int s = 0; s < 2; s++) {
            const float cx = s ? 176 : 66;
            const int pode = s ? M.pagina + 1 < paginas : M.pagina > 0;
            const uint32_t c = !pode ? 0xff3d4450u : hover(A_PAG, s ? 1 : -1, 0) ? C_BRANCO : C_SUAVE;
            const float q = s ? 4 : -4;
            tela_linha(cx - q, 161, cx + q, 170, 2.6f, c);
            tela_linha(cx + q, 170, cx - q, 179, 2.6f, c);
            if (pode) alvo(cx - 30, 136, 60, 60, A_PAG, s ? 1 : -1, 0);
        }
        txt(p, 121, 157, 21, 0, C_MUTE, 1);
    }
}

/* -- as configuracoes: uma linha por ajuste, so a opcao escolhida tem fundo ------------------- */
static float linha_ajuste(int k, const char *nome, const char *nota, int ultima)
{
    const float y = 150 + 118 * (float)k;
    txt(nome, 378, y + (nota ? 24 : 40), 26, 2, C_BRANCO, 0);
    if (nota) txt(nota, 378, y + 61, 20, 0, C_MUTE, 0);
    if (!ultima) tela_linha(378, y + 117.5f, 1264, y + 117.5f, 1.5f, C_LINHA);
    return y + 32;
}
static void linha_valor(int k, const char *nome, const char *v, int ultima)
{
    linha_ajuste(k, nome, NULL, ultima);
    txt(v, 1247, 150 + 118 * (float)k + 42, 23, 0, C_MUTE, 2);
}

/* o volume: uma barra que se arrasta com o gatilho */
static struct { float x, w; } s_vol;
static void barra_volume(float x, float y, float w)
{
    const float v = (float)g_aj.p.volume / 100.0f;
    const int hv = M.hover_tipo == A_VOLUME;
    tela_retangulo(x, y, w, 8, 4, 0xff333947u);
    if (v > 0) tela_retangulo(x, y, w * v < 8 ? 8 : w * v, 8, 4, C_VI);
    tela_circulo(x + w * v, y + 4, hv ? 16 : 13, C_BRANCO, 0);
    s_vol.x = x;
    s_vol.w = w;
    alvo(x - 24, y - 26, w + 48, 60, A_VOLUME, 0, 0);
}

/* os ajustes de video, iguais nas configuracoes e no menu lateral */
#define N_VIDEO 5
static struct { const char *op[5]; int n, sel, trava, por_que, linha, vale[5]; } s_v;
static void ajuste_video(int k)
{
    static char q3[40];
    memset(&s_v, 0, sizeof s_v);
    s_v.trava = 99;
    for (int i = 0; i < 5; i++) s_v.vale[i] = i;
#define OP(t, v) (s_v.vale[s_v.n] = (v), s_v.op[s_v.n++] = (t))
    if (k == 0) {
        s_v.linha = 6;
        OP("Hardware (HEVC)", 0); OP("Software (H.264)", 1);
        s_v.sel = g_aj.programa;
    } else if (k == 1) {
        static const char *const b[4] = {"70", "100", "125", "150"};
        s_v.linha = 0;
        OP(T(T_QUAL_AUTO), 0);
        for (int i = 0; i < 4; i++) { OP(b[i], i + 1); if (g_aj.qual && ajuste_kbps() == BIT[i]) s_v.sel = i + 1; }
        s_v.trava = rede_no_cabo() ? 99 : 3;
        s_v.por_que = T_BIT_SO_CABO;
    } else if (k == 2 && g_modelo.tipo == AP_FRACO) {
        s_v.linha = 15;
        OP(T(T_QUAL_AUTO), 0); OP("1440 x 1584", 5); OP("1728 x 1901", 6); OP("2304 x 2534 (Quest 2)", 2);
        s_v.trava = 3;
        s_v.por_que = T_SO_Q2;
        s_v.sel = g_aj.res == 5 ? 1 : g_aj.res == 6 ? 2 : 0;
    } else if (k == 2) {
        const int f = g_modelo.forte;
        s_v.linha = 15;
        OP(T(T_QUAL_AUTO), 0); OP("2016 x 2218", 1); OP("2304 x 2534", 2);
        snprintf(q3, sizeof q3, "2880 x 3168%s", f ? "" : " (Quest 3)");
        OP(q3, 4);
        s_v.trava = f ? 99 : 3;
        s_v.por_que = T_SO_Q3;
        for (int i = 0; i < 4; i++) if (s_v.vale[i] == g_aj.res) s_v.sel = i;
    } else if (k == 3) {
        s_v.linha = 2;
        OP(T(T_DESLA), 0); OP(T(T_LEVE), 1); OP(T(T_FORTE), 2);
        s_v.sel = g_aj.p.nitidez;
    } else {
        s_v.linha = 10;
        OP(T(T_NATURAL), 0); OP(T(T_VIVAS), 1);
        s_v.sel = g_aj.p.cores;
    }
#undef OP
}
/* As opcoes de s_v lado a lado: a escolhida tem fundo violeta, as outras sao so texto, as trancadas apagadas com um
 * cadeado. a_direita: x e onde termina; senao, onde comeca. */
static void opcoes(float x, float y, float h, float tam, int a_direita)
{
    const float borda = a_direita ? 17 : 15;
    float w[5], total = 0;
    for (int i = 0; i < s_v.n; i++) {
        w[i] = tela_medir(s_v.op[i], tam, i == s_v.sel ? 2 : 1) + 2 * borda + (i >= s_v.trava ? 21 : 0);
        total += w[i] + (i ? 4 : 0);
    }
    if (a_direita) x -= total;
    for (int i = 0; i < s_v.n; i++) {
        const int trava = i >= s_v.trava, on = i == s_v.sel, tipo = trava ? A_TRAVADA : A_OPC, a = trava ? s_v.por_que : s_v.linha, hv = hover(tipo, a, s_v.vale[i]);
        const uint32_t c = on ? 0xffffffffu : trava ? hv ? C_MUTE : 0xff4a515eu : hv ? C_BRANCO : C_SUAVE;
        if (on) tela_retangulo(x, y, w[i], h, 10, C_VI);
        else if (hv) tela_retangulo(x, y, w[i], h, 10, C_LINHA);
        txt_meio(s_v.op[i], x + borda, y, h, tam, on ? 2 : 1, c, 0);
        if (trava) cadeado(x + w[i] - borda - 7, y + h / 2, c);
        alvo(x - 2, y - 8, w[i] + 4, h + 16, tipo, a, s_v.vale[i]);
        x += w[i] + 4;
    }
}
static void escolha(float y, const char *const *op, int n, int sel, int linha)
{
    memset(&s_v, 0, sizeof s_v);
    s_v.n = n; s_v.sel = sel; s_v.trava = 99; s_v.linha = linha;
    for (int i = 0; i < n; i++) { s_v.op[i] = op[i]; s_v.vale[i] = i; }
    opcoes(1264, y, 48, 23, 1);
}

static const int NOME_VIDEO[N_VIDEO] = {T_CODEC, T_BITRATE, T_RES, T_NITIDEZ, T_CORES};

/* Sobre: o codigo que a camera do celular le (linktr.ee/lpzdev, QR 25 x 25, correcao M) */
static const uint32_t QR[25] = {0x1fc267f, 0x105e241, 0x175cf5d, 0x174ff5d, 0x175255d, 0x105d341, 0x1fd557f, 0x0019300, 0x07cea7d, 0x0895fbb, 0x1a09c45, 0x11f1c16, 0x1d6604f, 0x0a87037, 0x1baa67d, 0x11811b9, 0x05ff4f3, 0x0310700, 0x1d5587f, 0x1310b41, 0x05ff95d, 0x1f6935d, 0x160555d, 0x1394841, 0x1fa617f};

static void aba_config(void)
{
    const int secs[6] = {T_VIDEO, T_SOM, T_CONTROLES, T_LINGUA, T_AVANCADO, T_SOBRE};
    for (int k = 0; k < 6; k++) {
        const float y = 176 + (float)k * 68;
        const int on = k == M.sec;
        txt(T(secs[k]), 64, y, 27, on ? 2 : 0, on ? C_BRANCO : hover(A_SEC, k, 0) ? C_SUAVE : C_MUTE, 0);
        if (on) tela_retangulo(36, y + 2, 4, 28, 2, C_VI);
        alvo(20, y - 18, 300, 68, A_SEC, k, 0);
    }
    tela_linha(330.75f, 124, 330.75f, PH, 1.5f, C_LINHA);
    const char *lig[2] = {T(T_DESL), T(T_LIGADO)}, *liga[2] = {T(T_DESLA), T(T_LIGADA)};
    if (M.sec == 0) {
        for (int k = 0; k < N_VIDEO; k++) {
            ajuste_video(k);
            const float y = linha_ajuste(k, T(NOME_VIDEO[k]), k == 1 ? T(rede_no_cabo() ? T_MBPS : T_BIT_NOTA) : k == 2 ? T(T_POR_OLHO) : NULL, k == N_VIDEO - 1);
            opcoes(1264, y, 48, 23, 1);
        }
    } else if (M.sec == 1) {
        linha_ajuste(0, T(T_VOLUME), NULL, 0);
        barra_volume(860, 202, 330);
        char v[8];
        snprintf(v, sizeof v, "%d%%", g_aj.p.volume);
        txt(v, 1264, 192, 22, 1, C_SUAVE, 2);
        escolha(linha_ajuste(1, T(T_SONS), NULL, 1), lig, 2, g_aj.sons, 17);
    } else if (M.sec == 2) {
        escolha(linha_ajuste(0, T(T_VIBRACAO), NULL, 0), liga, 2, g_aj.vibrar, 4);
        escolha(linha_ajuste(1, T(T_DICAS), NULL, 0), lig, 2, g_aj.dicas, 18);
        linha_valor(2, T(T_L_MENU), T(T_L_MENU_V), 0);
        linha_valor(3, T(T_B_CENTRO), T(T_L_CENTRO_V), 0);
        linha_valor(4, T(T_L_OPTIONS), T(T_L_OPTIONS_V), 1);
    } else if (M.sec == 3) {
        const char *v[2] = {"Português", "English"};
        escolha(linha_ajuste(0, T(T_LINGUA), NULL, 1), v, 2, !pt(), 5);
    } else if (M.sec == 4) {
        escolha(linha_ajuste(0, T(T_DEBUG), NULL, 0), lig, 2, g_aj.debug, 16);
        const float y = linha_ajuste(1, T(T_RELATAR), NULL, 1), w = tela_medir(T(T_GUARDAR), 23, 1) + 34;
        const int hv = hover(A_RELATAR, 0, 0);
        if (hv) tela_retangulo(1264 - w, y, w, 48, 10, C_LINHA);
        txt_meio(T(T_GUARDAR), 1247, y, 48, 23, 1, hv ? C_BRANCO : C_SUAVE, 2);
        alvo(1264 - w, y - 8, w, 64, A_RELATAR, 0, 0);
    } else {
        tela_retangulo(378, 164, 886, 320, 18, C_BOTAO);
        txt(T(T_APOIE), 418, 204, 36, 2, C_BRANCO, 0);
        txt_meio(T(T_GRATIS), 418, 262, 34, 24, 1, C_SUAVE, 0);
        txt_meio(T(T_APOIE2), 418, 296, 34, 24, 1, C_SUAVE, 0);
        botao(418, 374, 300, 68, T(T_NAVEGADOR), 1, A_APOIAR, 0);
        tela_retangulo(976, 200, 248, 248, 14, 0xffffffffu);
        for (int j = 0; j < 25; j++)
            for (int i = 0; i < 25; i++) {
                int f = i;
                while (f < 25 && QR[j] >> f & 1) f++;
                if (f > i) { tela_retangulo(1000 + 8 * (float)i, 224 + 8 * (float)j, 8 * (float)(f - i), 8, 0, C_PAINEL); i = f; }
            }
        txt(T(T_VERSAO), 378, 526, 26, 2, C_BRANCO, 0);
        txt("NexoVR " APP_VERSAO, 1247, 528, 23, 0, C_MUTE, 2);
        txt(T(T_CREDITOS_V), 1264, 731, 18, 0, C_MUTE, 2);
    }
}

static void lembrete(void)
{
    tela_retangulo(0, 0, LW, PH, 28, 0xaa08090cu);
    const float w = 660, h = 330, x = (LW - w) / 2, y = 200;
    tela_retangulo(x, y, w, h, 16, C_PAINEL);
    tela_contorno(x, y, w, h, 16, 1.5f, C_LINHA);
    simbolo(x + 40, y + 52, 64);
    tela_texto(T(T_CURTINDO), x + 124, y + 86, 34, 2, C_BRANCO, 0);
    tela_texto(T(T_LEMB1), x + 48, y + 160, 24, 0, C_SUAVE, 0);
    tela_texto(T(T_LEMB2), x + 48, y + 194, 24, 0, C_SUAVE, 0);
    s_nalvos = 0;   /* com o aviso aberto, so ele responde */
    botao(x + 48, y + 236, 270, 64, T(T_APOIAR), 1, A_LEMB_SIM, 0);
    botao(x + 48 + 290, y + 236, 270, 64, T(T_AGORA_NAO), 0, A_LEMB_NAO, 0);
}

/* -- a tela de espera: do clique ate a imagem do jogo chegar, ou jogo aberto no PS5 sem imagem ---------
 * O painel inteiro vira a arte de fundo do jogo (a mesma que o PS5 mostra), com o nome e o andamento embaixo. Sem a
 * arte (ainda nao chegou, ou o jogo nao tem), a capa e o nome como antes. */
static void tela_carregando(void)
{
    jogo_t j;
    memset(&j, 0, sizeof j);
    void *img = NULL;
    int tem_fundo = 0;
    tela_retangulo(0, 0, LW, PH, 28, C_PAINEL);
    pthread_mutex_lock(&g_bib.trava);
    const int est = g_bib.estado;
    for (int i = 0; i < g_bib.n; i++)
        if (!strcmp(g_bib.jogos[i].id, M.espera)) { j = g_bib.jogos[i]; img = capa(&g_bib.jogos[i]); }
    if (g_bib.fundo_img && !strcmp(g_bib.fundo_id, M.espera)) {   /* desenha com a trava: a rede pode trocar a arte */
        tela_imagem_cobrir(g_bib.fundo_img, 0, 0, LW, PH, 28, 255);
        tem_fundo = 1;
    }
    pthread_mutex_unlock(&g_bib.trava);
    const int pedido = !strcmp(M.abrindo, M.espera);
    const char *linha1 = s_sem_imagem ? T(T_SEM_IMAGEM) : pedido && est == 1 ? T(T_ABRINDO) : T(T_INICIANDO);
    const char *linha2 = s_sem_imagem ? T(T_SEM_IMAGEM2) : pedido ? T(T_ESPERA) : T(T_JOGO_ABERTO);
    float xt, yt;
    if (tem_fundo) {
        tela_retangulo(28, PH - 218, LW - 56, 190, 20, 0xd00c0e14u);   /* a faixa escura de baixo, por cima da arte */
        tela_retangulo(52, PH - 196, 146, 146, 12, C_BOTAO);
        if (img) tela_imagem(img, 52, PH - 196, 146, 146, 12, 255);
        xt = 226;
        yt = PH - 150;
    } else {
        tela_retangulo(120, 200, 340, 340, 18, C_BOTAO);
        if (img) tela_imagem(img, 120, 200, 340, 340, 18, 255);
        xt = 520;
        yt = 290;
    }
    char nome[128];
    snprintf(nome, sizeof nome, "%s", j.nome[0] ? j.nome : M.espera);
    cortar_nome(nome, 40, 2, LW - xt - 80);
    tela_texto(nome, xt, yt, 40, 2, C_BRANCO, 0);
    tela_texto(linha1, xt, yt + 46, 27, 1, s_sem_imagem ? C_ERRO : C_VI, 0);
    tela_texto(linha2, xt, yt + 82, 22, 0, tem_fundo ? C_SUAVE : C_MUTE, 0);
    if (s_sem_imagem) s_anim[2] = 0;
    else { s_anim[0] = xt; s_anim[1] = yt + 100; s_anim[2] = 600; s_anim[3] = 8; }   /* a barrinha anda no shader */
    {   /* sair da espera: volta ao menu inteiro */
        const int hv = hover(A_SAIR_ESPERA, 0, 0);
        const float w = tela_medir(T(T_MENU), 24, 2) + 86;
        tela_retangulo(32, 32, w, 56, 14, hv ? C_VI : 0xd00c0e14u);
        simbolo(46, 47, 44);
        tela_texto(T(T_MENU), 102, 69, 24, 2, C_BRANCO, 0);
        alvo(32, 32, w, 56, A_SAIR_ESPERA, 0, 0);
    }
}

/* -- o menu resumido, a esquerda, durante o jogo; Ajustes abre um segundo painel ao lado ---------------- */
#define MW 410.0f
#define MH 676.0f
#define MA_X 426.0f          /* o painel dos ajustes */
#define MA_W 486.0f
static void nome_em_linhas(const char *nome, float x, float cabe)
{
    char a[128], b[128] = "";
    snprintf(a, sizeof a, "%s", nome);
    while (tela_medir(a, 24, 2) > cabe) {   /* o que nao cabe desce, palavra por palavra */
        char *e = strrchr(a, ' ');
        if (!e) break;
        *e = 0;
        snprintf(b, sizeof b, "%s", nome + (e - a) + 1);
    }
    cortar_nome(a, 24, 2, cabe);
    cortar_nome(b, 24, 2, cabe);
    txt_meio(a, x, b[0] ? 36 : 51, 30, 24, 2, C_BRANCO, 0);
    txt_meio(b, x, 66, 30, 24, 2, C_BRANCO, 0);
}

static void mini(void)
{
    tela_retangulo(0, 0, MW, MH, 28, C_PAINEL);
    char nome[128] = "NexoVR", l[96];
    void *img = NULL;
    pthread_mutex_lock(&g_bib.trava);
    for (int i = 0; i < g_bib.n; i++)
        if (g_bib.aberto[0] && !strcmp(g_bib.jogos[i].id, g_bib.aberto)) { snprintf(nome, sizeof nome, "%s", g_bib.jogos[i].nome); img = capa(&g_bib.jogos[i]); }
    pthread_mutex_unlock(&g_bib.trava);
    if (img) tela_imagem(img, 28, 28, 76, 76, 10, 255);
    else simbolo(28, 46, 76);
    nome_em_linhas(nome, 122, 264);

    const int hv0 = hover(A_MINI, 0, 0);
    tela_retangulo(24, 130, MW - 48, 68, 12, C_VI);
    if (hv0) tela_contorno(24, 130, MW - 48, 68, 12, 3, C_BRANCO);
    icone(0, 52, 164, C_BRANCO);
    txt_meio(T(T_B_JOGO), 76, 130, 68, 25, 2, C_BRANCO, 0);
    alvo(24, 130, MW - 48, 68, A_MINI, 0, 0);
    static const int icones[5] = {5, 6, 2, 7, 9};
    const int nomes[5] = {T_TROCAR, T_AJUSTES, T_B_CENTRO, T_MENU_COMPLETO, T_CLOSE_GAME};
    const int rows = biblio_ligada() && g_bib.aberto[0] ? 5 : 4;   /* a game to close */
    const float step = rows == 5 ? 58 : 69, mid = (step - 1) / 2;
    for (int i = 0; i < rows; i++) {
        const float y = 206 + step * (float)i;
        const int hv = hover(A_MINI, i + 1, 0), on = hv || (i == 1 && M.ajustes);
        tela_linha(28, y + step - 0.5f, MW - 28, y + step - 0.5f, 1.5f, C_LINHA);
        if (on) tela_retangulo(12, y + 1, MW - 24, step - 3, 12, C_LINHA);
        const uint32_t c = on ? C_BRANCO : 0xffd5dae3u;
        icone(icones[i], 40, y + mid, c);
        txt_meio(T(nomes[i]), 76, y, step - 1, 25, on ? 2 : 1, c, 0);
        if (i == 1) {
            const float q = M.ajustes ? -4 : 4;
            tela_linha(376 - q, y + mid - 8, 376 + q, y + mid, 2.4f, C_MUTE);
            tela_linha(376 + q, y + mid, 376 - q, y + mid + 8, 2.4f, C_MUTE);
        }
        alvo(12, y, MW - 24, step - 1, A_MINI, i + 1, 0);
    }
    icone(8, 41, 527, C_SUAVE);
    barra_volume(76, 523, 298);
    tela_linha(28, 568.5f, MW - 28, 568.5f, 1.5f, C_LINHA);
    float b, d, q;
    int per;
    const int tem = ao_vivo(&b, &d, &q, &per), cabo = rede_no_cabo();
    icone_caminho(cabo ? 36 : 42, 602, cabo, 3, C_VI);
    if (tem) snprintf(l, sizeof l, "%s  ·  %s  ·  %.0f Mbps", T(cabo ? T_CABO : T_WIFI), video_e_hevc() ? "Hardware" : "Software", (double)b);   /* o que chega de fato, nao o que foi pedido */
    else snprintf(l, sizeof l, "%s", T(cabo ? T_CABO : T_WIFI));
    txt(l, cabo ? 54 : 70, 590, 21, 1, C_SUAVE, 0);
    l[0] = 0;
    if (tem) snprintf(l, sizeof l, "%.0f fps  ·  %.0f ms", (double)q, (double)d);
    if (bateria() >= 0) snprintf(l + strlen(l), sizeof l - strlen(l), "%s%s %d%%", tem ? "  ·  " : "", T(T_BATERIA_C), bateria());
    txt(l, 28, 624, 19, 0, C_MUTE, 0);

    if (!M.ajustes) return;
    tela_retangulo(MA_X, 0, MA_W, MH, 28, C_PAINEL);
    for (int k = 0; k < N_VIDEO; k++) {
        const float y = 34 + 126 * (float)k;
        ajuste_video(k);
        if (k == 2) {   /* so as que este Quest consegue mostrar */
            if (!g_modelo.forte) s_v.n = 3;
            else for (int i = 1; i < 3; i++) { s_v.op[i] = s_v.op[i + 1]; s_v.vale[i] = s_v.vale[i + 1]; s_v.n = 3; s_v.sel = g_aj.res == 0 ? 0 : g_aj.res == 2 ? 1 : g_aj.res == 4 ? 2 : -1; }
        }
        txt(T(NOME_VIDEO[k]), MA_X + 32, y, 19, 1, C_MUTE, 0);
        opcoes(MA_X + 32 - (s_v.sel == 0 ? 0 : 15), y + 30, 46, 21, 0);
        if (k < N_VIDEO - 1) tela_linha(MA_X + 32, y + 93.5f, MA_X + MA_W - 32, y + 93.5f, 1.5f, C_LINHA);
    }
}

/* -- a Tela do PS5: o fundo enquanto a imagem nao chega (a imagem vem por cima, no GL) -------- */
#define TV_H 742.5f
static void moldura_tv(void)
{
    tela_retangulo(0, 0, LW, TV_H, 20, 0xff0d0f14u);
    tela_texto(T(T_CONECTANDO_TV), LW / 2, TV_H / 2, 30, 0, C_SUAVE, 1);
    tela_texto(T(T_SEM_TV2), LW / 2, TV_H / 2 + 46, 22, 0, C_MUTE, 1);
}

/* a direita das abas: a carga do Quest; jogando, tambem por onde a imagem vem */
static void estado_topo(void)
{
    const int b = bateria();
    char l[64] = "";
    if (s_vivo) snprintf(l, sizeof l, "%s", T(rede_no_cabo() ? T_CABO : T_WIFI));
    if (b >= 0) snprintf(l + strlen(l), sizeof l - strlen(l), "%s%d%%", s_vivo ? "  ·  " : "", b);
    if (!l[0]) return;
    const uint32_t c = b >= 0 && b <= 15 && !s_vivo ? C_ERRO : C_SUAVE;
    const float x = LW - 48 - txt(l, LW - 48, 60, 23, 1, c, 2);
    if (s_vivo) { icone_caminho(x - (rede_no_cabo() ? 19 : 26), 74, rede_no_cabo(), 3, C_VI); return; }
    tela_contorno(x - 43, 66, 28, 16, 4, 2, c);
    tela_retangulo(x - 40, 69, 22 * (float)(b < 5 ? 5 : b) / 100, 10, 1.5f, carregando() ? C_VERDE : c);
    tela_retangulo(x - 13, 71, 3, 6, 1, c);
}

static void desenhar_tudo(void)
{
    s_nalvos = 0;
    s_anim[2] = 0;
    tela_limpar();
    if (M.modo == MODO_MINI) {
        mini();
        tela_enviar(s_tex);
        return;
    }
    if (M.modo == MODO_TV) {
        moldura_tv();
        barra();
        tela_enviar(s_tex);
        return;
    }
    if (s_carregando) {   /* a espera do jogo ocupa o painel inteiro */
        tela_carregando();
        barra();
        tela_enviar(s_tex);
        return;
    }
    tela_retangulo(0, 0, LW, PH, 28, C_PAINEL);
    simbolo(40, 56, 68);
    {   /* o nome, com a letra da marca (e um desenho nosso, nao a fonte) */
        static void *marca;
        static int tentou;
        if (!tentou) { tentou = 1; marca = tela_abrir_png(MARCA_NOME, sizeof MARCA_NOME); }
        tela_imagem(marca, 122, MARCA_TOPO, MARCA_W, MARCA_H, 0, 255);
    }
    const int abas[3] = {T_CONEXAO, T_BIBLIOTECA, T_CONFIG};
    float x = 320;
    for (int i = 0; i < 3; i++) {
        const int hv = hover(A_ABA, i, 0);
        const float w = tela_texto(T(abas[i]), x, 83, 30, i == M.aba ? 2 : 0, i == M.aba ? C_BRANCO : hv ? C_SUAVE : C_MUTE, 0);
        if (i == M.aba) tela_retangulo(x, 118, w, 4, 2, C_VI);
        alvo(x - 16, 30, w + 32, 94, A_ABA, i, 0);
        x += w + 64;
    }
    if (M.aba || !(s_ps5 || biblio_ligada()) || s_vivo) estado_topo();   /* na conexao pronta a carga ja esta no cartao */
    tela_linha(0, 124.75f, LW, 124.75f, 1.5f, C_LINHA);
    if (M.aba == 0) aba_conexao();
    else if (M.aba == 1) aba_biblioteca();
    else aba_config();
    barra();
    if (U.janela && M.aba == 0) janela_ligar();
    if (R.janela && M.aba == 2) janela_relato();
    if (recado_vivo()) {
        const float w = tela_medir(T(s_recado.t), 24, 1) + 64;
        tela_retangulo((LW - w) / 2, PH - 84, w, 60, 30, C_BRANCO);
        tela_texto(T(s_recado.t), LW / 2, PH - 45, 24, 1, C_MARINHO, 1);
    }
    if (M.lembrete) lembrete();
    tela_enviar(s_tex);
}

/* -- cliques ---------------------------------------------------------------------------------- */
void entrada_recentrar(void);
static void colocar_na_frente(void);
static int s_mao_ativa = 1;

static int relatar_problema(void)
{
    char arq[480], c[1600], jogo[128];
    nome_do_jogo(R.jogo, jogo, sizeof jogo);
    snprintf(arq, sizeof arq, "%s/nexovr-report.txt", s_pasta);
    snprintf(c, sizeof c,
             "NexoVR report\n\n%s\n\nlast game %s (%s)\napp %s  PS5 %s  headset %s\ngame %s  path %s\nvideo %d x %d %s, %d kbps, quality %d\n"
             "frames %.0f fps, delay %.0f ms, round trip %.1f ms, decode %.1f ms, GPU %.1f ms\neye %d x %d, battery %d\n\n",
             R.texto, R.jogo[0] ? R.jogo : "-", jogo, APP_VERSAO, g_bib.versao_ps5[0] ? g_bib.versao_ps5 : "-", g_modelo.nome, s_jogo[0] ? s_jogo : "-", rede_no_cabo() ? "usb" : "wifi",
             video_largura(), video_altura(), video_e_hevc() ? "HEVC" : "H.264", video_kbps(), g_aj.qual, (double)g_stat[0], (double)g_stat[1],
             (double)g_stat[2], (double)g_info.abrir, (double)g_info.gpu, g_info.w, g_info.h, bateria());
    if (diario_gravar(arq, c) != 0) return -1;
    static const char sem[] = "\n===== PS5 not connected: no PS5 log =====\n";
    if (!biblio_pedir_registro()) diario_anexar((const uint8_t *)sem, sizeof sem - 1);   /* o do PS5 entra no fim do arquivo quando chegar */
    relato_enviar(arq);
    return 0;
}

static void clicar(const alvo_t *a)
{
    som_bip(2);
    entrada_toque(s_mao_ativa, 0.35f);
    switch (a->tipo) {
    case A_ABA: M.aba = a->a; M.abrindo[0] = 0; s_mexeu_ms = agora_ms(); break;
    case A_SEC: M.sec = a->a; s_mexeu_ms = agora_ms(); break;
    case A_ABRIR_BIB: M.aba = 1; s_mexeu_ms = agora_ms(); break;
    case A_PAG: M.pagina += a->a; if (M.pagina < 0) M.pagina = 0; s_mexeu_ms = agora_ms(); break;
    case A_TRAVADA: recado(a->a); break;
    case A_TESTAR:
        if (g_bib.aberto[0]) recado(T_TESTE_JOGO);   /* mediria o jogo junto, e o jogo engasgaria */
        else biblio_testar();
        break;
    case A_LIGAR: U.janela = 1; break;
    case A_DIGITAR: U.janela = 2; U.ip[0] = 0; break;
    case A_FECHAR: U.janela = 0; break;
    case A_CLOSE_GAME:
        if (!a->a) { U.janela = 3; break; }
        U.janela = 0;
        if (biblio_ligada() && g_bib.aberto[0]) biblio_fechar_jogo();
        break;
    case A_PERGUNTA: marcar_envio(0, a->a ? 0 : DESCANSO_MS); break;
    case A_CANCELAR: U.envia_ms = 0; U.atualiza = 0; break;
    case A_TECLA: {
        const size_t k = strlen(U.ip);
        if (a->a == 11) { if (k) U.ip[k - 1] = 0; }
        else if (k + 1 < sizeof U.ip) { U.ip[k] = a->a == 9 ? '.' : a->a == 10 ? '0' : (char)('1' + a->a); U.ip[k + 1] = 0; }
        break;
    }
    case A_PROCURAR: if (atu_ip(U.ip) != 0) recado(T_IP_RUIM); break;
    case A_NOVA:
        if (g_bib.aberto[0] && biblio_ligada()) recado(T_FECHE_ATU);
        else if (app_velho()) atu_baixar();   /* primeiro o app; quando ele voltar, o PS5 (ligar_quadro) */
        else marcar_envio(1, atu_falta_ms(agora_ms(), U.limpo_ms));
        break;
    case A_ATUALIZAR: biblio_atualizar_app(); recado(T_ATUALIZANDO); break;
    case A_APOIAR: if (tela_abrir_link("https://linktr.ee/lpzdev") != 0) recado(T_SEM_NAV); break;
    case A_RELATAR: R.janela = 1; R.folha = 0; R.mudou++; break;
    case A_LETRA:
        R.mudou++;
        if (a->a < 29) {
            rel_por(R.texto, TECLAS[R.folha][a->a / 10][a->a % 10]);
            if (R.folha == 2) R.folha = 0;    /* um acento por vez: volta para as letras */
        } else if (a->a == 29) rel_apagar(R.texto);
        else if (a->a == 31) rel_por(R.texto, " ");
        else R.folha = R.folha == (a->a == 30 ? 1 : 2) ? 0 : a->a == 30 ? 1 : 2;
        break;
    case A_REL:
        R.mudou++;
        if (!a->a) R.janela = 0;              /* o que foi escrito fica, se a pessoa voltar */
        else if (rel_vazio(R.texto)) recado(T_REL_VAZIO);
        else if (relatar_problema() == 0) R.janela = 2;
        else recado(T_RELATAR_NAO);
        break;
    case A_JOGO: {
        char id[16] = "";
        int vr1 = 0, ja = 0;
        pthread_mutex_lock(&g_bib.trava);
        if (a->a < g_bib.n) {
            snprintf(id, sizeof id, "%s", g_bib.jogos[a->a].id);
            vr1 = g_bib.jogos[a->a].vr1;
            ja = !strcmp(id, g_bib.aberto);
        }
        pthread_mutex_unlock(&g_bib.trava);
        if (ja && s_vivo) atomic_store(&g_menu_aberto, 0);   /* ja esta aberto: volta para ele */
        else if (id[0]) {
            snprintf(M.abrindo, sizeof M.abrindo, "%s", id);
            M.clique_ms = agora_ms();
            M.dispensou = 0;
            const int mi = meta_de(id, 1);
            if (mi >= 0) { s_meta[mi].uso = (long long)time(NULL); meta_gravar(); }
            if (vr1) recado(T_VR1_RECADO);
            biblio_abrir(id);
            biblio_pedir_fundo(id);
        }
        break;
    }
    case A_FAV: {
        char id[16] = "";
        pthread_mutex_lock(&g_bib.trava);
        if (a->a < g_bib.n) snprintf(id, sizeof id, "%s", g_bib.jogos[a->a].id);
        pthread_mutex_unlock(&g_bib.trava);
        const int mi = id[0] ? meta_de(id, 1) : -1;
        if (mi >= 0) { s_meta[mi].fav = !s_meta[mi].fav; meta_gravar(); }
        break;
    }
    case A_SAIR_ESPERA: M.abrindo[0] = 0; M.dispensou = 1; M.aba = 1; break;
    case A_OPC: {
        const int v = a->b;
        perfil_t *p = &g_aj.p;
        switch (a->a) {
        case 0:
            g_aj.qual = v ? 3 : 0;
            if (v) g_aj.kbps = BIT[v - 1];
            s_corte = 0;
            video_mandar_kbps(ajuste_kbps());
            break;
        case 2: p->nitidez = v; break;
        case 4: g_aj.vibrar = v; break;
        case 5: g_aj.lingua = v ? 1 : 2; break;
        case 6: g_aj.programa = v; video_mandar_codec(v); break;
        case 8: g_aj.bib_lista = v; M.pagina = 0; break;
        case 10: p->cores = v; break;
        case 15: g_aj.res = v; break;
        case 16: g_aj.debug = v; break;
        case 17: g_aj.sons = v; break;
        case 18: g_aj.dicas = v; break;
        case 19: g_aj.bib_tipo = v; M.pagina = 0; s_mexeu_ms = agora_ms(); break;
        default: break;
        }
        ajustes_gravar();
        break;
    }
    case A_BARRA:
        if (a->a == 0 && s_vivo) atomic_store(&g_menu_aberto, 0);
        else if (a->a == 1 && M.modo == MODO_TV) M.modo = MODO_CHEIO;
        else if (a->a == 1 && !tv_pode()) recado(T_TV_SO);
        else if (a->a == 1) M.modo = MODO_TV;
        else if (a->a == 2) { entrada_recentrar(); colocar_na_frente(); }
        else if (a->a == 3 && s_pass_ok && !s_vivo) { g_aj.ambiente = !g_aj.ambiente; ajustes_gravar(); }
        else if (a->a == 4) { g_aj.plano = !g_aj.plano; ajustes_gravar(); }
        break;
    case A_MINI:
        if (a->a == 0) atomic_store(&g_menu_aberto, 0);
        else if (a->a == 1) { M.modo = MODO_CHEIO; M.aba = 1; M.dispensou = 1; colocar_na_frente(); }   /* trocar de jogo */
        else if (a->a == 2) M.ajustes = !M.ajustes;
        else if (a->a == 3) { entrada_recentrar(); colocar_na_frente(); }
        else if (a->a == 5) { M.modo = MODO_CHEIO; M.aba = 0; M.dispensou = 1; U.janela = 3; colocar_na_frente(); }
        else { M.modo = MODO_CHEIO; M.dispensou = 1; colocar_na_frente(); }
        break;
    case A_LEMB_SIM: M.lembrete = 0; g_aj.lembrete = 1; ajustes_gravar(); M.aba = 2; M.sec = 5; break;
    case A_LEMB_NAO: M.lembrete = 0; g_aj.lembrete = 1; ajustes_gravar(); break;
    default: break;
    }
}

/* -- o painel no espaco ---------------------------------------------------------------------- */
typedef struct { float lw, lh, larg_m, yaw, topo; } geo_t;
static geo_t geo(void)
{
    if (M.modo == MODO_MINI) {   /* a esquerda, mesma escala; com os ajustes abertos cresce so para a direita */
        const float w = M.ajustes ? MA_X + MA_W : MW;
        return (geo_t){w, MH, w * LARG_M / LW, 0.53f - (w - MW) * LARG_M / LW * 0.5f / RAIO, 0.20f};
    }
    return (geo_t){LW, LH, LARG_M, 0, 0.30f};
}

/* o que se ve: surge crescendo um pouco; a capa do jogo cresce enquanto vira a imagem */
static geo_t geo_vista(void)
{
    geo_t g = geo();
    const float k = s_solta > 0 ? 1.0f + 0.35f * s_solta : 0.94f + 0.06f * s_opac, alto = g.larg_m * g.lh / g.lw;
    g.larg_m *= k;
    g.topo += (k - 1.0f) * alto * 0.5f;
    return g;
}

static float s_lugar[4], s_cabeca[4], s_cab_pos[3];   /* centro x,y,z e giro; cabeca de agora */
static int s_colocar = 1;
static float s_cursor[3];
static struct { float a[3], b[3]; int tem; } s_laser;
static float s_gat_antes[2];

static void colocar_na_frente(void) { s_colocar = 1; }

static void girar(const float q[4], const float v[3], float o[3])
{
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float tx = 2 * (y * v[2] - z * v[1]), ty = 2 * (z * v[0] - x * v[2]), tz = 2 * (x * v[1] - y * v[0]);
    o[0] = v[0] + w * tx + (y * tz - z * ty);
    o[1] = v[1] + w * ty + (z * tx - x * tz);
    o[2] = v[2] + w * tz + (x * ty - y * tx);
}

static void colocar_agora(void)
{
    const float fr[3] = {0, 0, -1};
    float f[3];
    girar(s_cabeca, fr, f);
    memcpy(s_lugar, s_cab_pos, 12);
    s_lugar[1] += (float)g_aj.pos_alt / 100.0f;   /* a altura que a pessoa deixou com a alca */
    s_lugar[3] = atan2f(-f[0], -f[2]);
    s_colocar = 0;
}

/* raio do controle -> ponto no desenho (x, y em unidades); 1 = acertou */
static int acertar(const geo_t *g, const float o[3], const float d[3], float *ux, float *uy, float *t)
{
    const float giro = s_lugar[3] + g->yaw;
    const float c = cosf(giro), s = sinf(giro);
    const float px = o[0] - s_lugar[0], pz = o[2] - s_lugar[2];
    const float lx = px * c - pz * s, lz = px * s + pz * c, ly = o[1];
    const float dx = d[0] * c - d[2] * s, dz = d[0] * s + d[2] * c, dy = d[1];
    const float alto = g->larg_m * g->lh / g->lw, topo = s_lugar[1] + g->topo;
    float tt, u;
    if (g_aj.plano) {   /* um plano a RAIO de distancia, de frente para o centro */
        if (dz > -1e-4f) return 0;
        tt = (-RAIO - lz) / dz;
        if (tt <= 0) return 0;
        u = (lx + tt * dx) / g->larg_m + 0.5f;
    } else {
        const float A = dx * dx + dz * dz, B = 2 * (lx * dx + lz * dz), C = lx * lx + lz * lz - RAIO * RAIO;
        const float disc = B * B - 4 * A * C;
        if (A < 1e-6f || disc < 0) return 0;
        tt = (-B + sqrtf(disc)) / (2 * A);
        if (tt <= 0) return 0;
        u = atan2f(lx + tt * dx, -(lz + tt * dz)) / (g->larg_m / RAIO) + 0.5f;
    }
    const float hy = ly + tt * dy, v = (topo - hy) / alto;
    *t = tt;
    if (u < 0 || u > 1 || v < 0 || v > 1) return 0;
    *ux = u * g->lw;
    *uy = v * g->lh;
    return 1;
}

/* Onde o raio do controle fura o cilindro em volta da pessoa (o do painel, sem os limites dele): o angulo
 * em volta e a altura. E o que a alca segue: o painel gira e sobe junto com o controle. */
static int raio_em_volta(const float o[3], const float d[3], float *ang, float *alt)
{
    const float px = o[0] - s_lugar[0], pz = o[2] - s_lugar[2];
    const float A = d[0] * d[0] + d[2] * d[2], B = 2 * (px * d[0] + pz * d[2]), C = px * px + pz * pz - RAIO * RAIO;
    const float disc = B * B - 4 * A * C;
    if (A < 1e-4f || disc < 0) return 0;
    const float t = (-B + sqrtf(disc)) / (2 * A);
    if (t <= 0) return 0;
    *ang = atan2f(-(px + t * d[0]), -(pz + t * d[2]));
    *alt = o[1] + t * d[1];
    return 1;
}
static struct { int mao; float ang, alt; double antes_ms; } s_pega = {.mao = -1};

static int s_vol_mao = -1;   /* a mao que esta arrastando o volume */
static void volume_em(float x)
{
    int v = (int)lroundf((x - s_vol.x) / s_vol.w * 20.0f) * 5;   /* de 5 em 5 */
    v = v < 0 ? 0 : v > 100 ? 100 : v;
    if (v == g_aj.p.volume) return;
    g_aj.p.volume = v;
    entrada_toque(s_vol_mao, 0.12f);
}

static const alvo_t *alvo_em(float x, float y)
{
    const alvo_t *achou = NULL;
    for (int i = 0; i < s_nalvos; i++) {   /* o ultimo desenhado ganha (por cima) */
        const alvo_t *a = &s_alvos[i];
        if (x >= a->x && x <= a->x + a->w && y >= a->y && y <= a->y + a->h && a->tipo != A_BARRA_AREA) achou = a;
    }
    return achou;
}

static int na_barra(float x, float y)
{
    for (int i = 0; i < s_nalvos; i++)
        if (s_alvos[i].tipo == A_BARRA_AREA && x >= s_alvos[i].x - 10 && x <= s_alvos[i].x + s_alvos[i].w + 10 &&
            y >= s_alvos[i].y - 10 && y <= s_alvos[i].y + s_alvos[i].h + 10)
            return 1;
    return 0;
}

/* -- GL ------------------------------------------------------------------------------------- */
static GLuint s_prog_p, s_prog_l, s_prog_tv, s_vao;
static struct { GLint p, v, lugar, forma, s, cursor, srgb, tam, escala, anim, tempo, plano, opac, pag; } u_p;
static struct { GLint p, v, a, b, e; } u_l;
static GLuint s_prog_h;
static struct { GLint p, v, giro, cx, rec, pos, s, srgb, opac, anel; } u_h;
static struct { GLint p, v, lugar, forma, s, srgb, recorte, plano; } u_tv;
extern int g_saida_srgb;
#define COLUNAS 64

#define VS_CILINDRO \
    "uniform mat4 p,v;uniform vec4 lugar,forma;uniform float plano;out vec2 uv;\n" \
    "void main(){float col=float(gl_VertexID>>1),lin=float(gl_VertexID&1);float u=col/64.;\n" \
    "  float a=(u-.5)*forma.y;vec3 l=vec3(forma.x*sin(a),forma.w-lin*forma.z,-forma.x*cos(a));\n" \
    "  if(plano>.5)l=vec3(a*forma.x,l.y,-forma.x);\n" \
    "  float c=cos(lugar.w),s=sin(lugar.w);vec3 m=vec3(l.x*c+l.z*s,l.y,-l.x*s+l.z*c)+vec3(lugar.x,0.,lugar.z);\n" \
    "  uv=vec2(u,lin);gl_Position=p*v*vec4(m,1.);}\n"
static const char *VS_P = "#version 300 es\nprecision highp float;\n" VS_CILINDRO;
static const char *FS_P =
    "#version 300 es\nprecision mediump float;uniform sampler2D s;uniform vec3 cursor;uniform float srgb,tempo,opac,pag;\n"
    "uniform vec2 tam,escala;uniform vec4 anim;in vec2 uv;out vec4 o;\n"
    "vec3 lin(vec3 c){return mix(c/12.92,pow((c+.055)/1.055,vec3(2.4)),step(.04045,c));}\n"
    "void main(){vec4 c=texture(s,uv*escala);vec3 r=c.a>0.?c.rgb/c.a:vec3(0.);\n"
    "  vec2 q=uv*tam;if(q.y>126.&&q.y<780.)r=mix(vec3(.086,.098,.125),r,pag);\n"   /* trocou de pagina: o conteudo entra num clarear */
    "  r=mix(r,lin(r),srgb);o=vec4(r*c.a,c.a);\n"
    "  if(anim.z>0.&&q.x>anim.x&&q.x<anim.x+anim.z&&q.y>anim.y&&q.y<anim.y+anim.w){\n"   /* barrinha do carregando */
    "    float f=(q.x-anim.x)/anim.z,p=fract(tempo*.55)*1.4-.2;float k=step(abs(f-p),.15);\n"
    "    vec3 cor=mix(vec3(.022,.026,.04),vec3(.31,.19,1.),k);o=vec4(mix(cor,lin(cor),0.),1.);}\n"
    "  if(cursor.z>0.){float d=length((uv-cursor.xy)*tam);float k=1.-smoothstep(6.,8.,d);\n"
    "    o=vec4(mix(o.rgb,vec3(1.),k),max(o.a,k));}o*=opac;}\n";
static const char *VS_L =
    "#version 300 es\nprecision highp float;uniform mat4 p,v;uniform vec3 a,b,e;out float f;\n"
    "void main(){float t=float(gl_VertexID>>1),lado=float(gl_VertexID&1)*2.-1.;vec3 m=mix(a,b,t);\n"
    "  vec3 s=normalize(cross(b-a,e-m))*.0016*lado;f=mix(.85,.2,t);gl_Position=p*v*vec4(m+s,1.);}\n";
static const char *FS_L =
    "#version 300 es\nprecision mediump float;in float f;out vec4 o;void main(){o=vec4(vec3(f),f);}\n";
static const char *VS_TV = "#version 300 es\nprecision highp float;\n" VS_CILINDRO;
static const char *FS_TV =
    "#version 300 es\n#extension GL_OES_EGL_image_external_essl3 : require\nprecision mediump float;\n"
    "uniform mediump samplerExternalOES s;uniform float srgb;uniform vec2 recorte;in vec2 uv;out vec4 o;\n"
    "vec3 lin(vec3 c){return mix(c/12.92,pow((c+.055)/1.055,vec3(2.4)),step(.04045,c));}\n"
    "void main(){vec3 r=texture(s,uv*recorte).rgb;o=vec4(mix(r,lin(r),srgb),1.);}\n";

/* o aviso por cima do jogo e o circulo de recentralizar: um cartao plano preso a cabeca */
static const char *VS_H =
    "#version 300 es\nprecision highp float;uniform mat4 p,v;uniform vec4 giro,cx,rec;uniform vec3 pos;out vec2 uv,q;\n"
    "vec3 roda(vec3 a){vec3 t=2.*cross(giro.xyz,a);return a+giro.w*t+cross(giro.xyz,t);}\n"
    "void main(){vec2 k=vec2(float(gl_VertexID>>1),float(gl_VertexID&1));q=k*2.-1.;uv=mix(rec.xy,rec.zw,k);\n"
    "  vec3 l=vec3(cx.x+(k.x-.5)*cx.z,cx.y+(.5-k.y)*cx.w,-1.3);gl_Position=p*v*vec4(pos+roda(l),1.);}\n";
static const char *FS_H =
    "#version 300 es\nprecision mediump float;uniform sampler2D s;uniform float srgb,opac,anel;in vec2 uv,q;out vec4 o;\n"
    "vec3 lin(vec3 c){return mix(c/12.92,pow((c+.055)/1.055,vec3(2.4)),step(.04045,c));}\n"
    "void main(){if(anel>0.){float d=length(q),b=smoothstep(.70,.74,d)*(1.-smoothstep(.92,.96,d));\n"
    "    float a=atan(q.x,-q.y)/6.2831853;a=a<0.?a+1.:a;float k=step(a,anel);\n"
    "    vec3 c=mix(vec3(.10,.12,.16),vec3(.588,.471,1.),k);o=vec4(mix(c,lin(c),srgb),1.)*b*mix(.6,1.,k);return;}\n"
    "  vec4 c=texture(s,uv);vec3 r=c.a>0.?c.rgb/c.a:vec3(0.);o=vec4(mix(r,lin(r),srgb)*c.a,c.a)*opac;}\n";

static GLuint sombra(GLenum t, const char *s)
{
    GLuint h = glCreateShader(t);
    glShaderSource(h, 1, &s, NULL);
    glCompileShader(h);
    GLint ok = 0;
    glGetShaderiv(h, GL_COMPILE_STATUS, &ok);
    if (!ok) { char l[1024]; glGetShaderInfoLog(h, sizeof l, NULL, l); LOGW("menu: shader: %s", l); }
    return h;
}
static GLuint prog(const char *v, const char *f)
{
    GLuint p = glCreateProgram(), a = sombra(GL_VERTEX_SHADER, v), b = sombra(GL_FRAGMENT_SHADER, f);
    glAttachShader(p, a);
    glAttachShader(p, b);
    glLinkProgram(p);
    glDeleteShader(a);
    glDeleteShader(b);
    return p;
}

void tela_subir_textura(unsigned tex, const void *px, int w, int h)
{
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glGenerateMipmap(GL_TEXTURE_2D);
}

void tela_subir_parte(unsigned tex, const void *px, int passo, int w, int h)
{
    static int feito;
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    if (!feito) { glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL); feito = 1; }
    glPixelStorei(GL_UNPACK_ROW_LENGTH, passo);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
}

void menu_iniciar(JavaVM *vm, const char *lingua_quest, int passthrough)
{
    snprintf(s_lingua_quest, sizeof s_lingua_quest, "%s", lingua_quest ? lingua_quest : "en");
    s_pass_ok = passthrough;
    s_prog_p = prog(VS_P, FS_P);
    s_prog_l = prog(VS_L, FS_L);
    s_prog_tv = prog(VS_TV, FS_TV);
    s_prog_h = prog(VS_H, FS_H);
#define U(x, pr, n) x.n = glGetUniformLocation(pr, #n)
    U(u_p, s_prog_p, p); U(u_p, s_prog_p, v); U(u_p, s_prog_p, lugar); U(u_p, s_prog_p, forma); U(u_p, s_prog_p, s);
    U(u_p, s_prog_p, cursor); U(u_p, s_prog_p, srgb); U(u_p, s_prog_p, tam); U(u_p, s_prog_p, escala);
    U(u_p, s_prog_p, anim); U(u_p, s_prog_p, tempo); U(u_p, s_prog_p, plano);
    U(u_p, s_prog_p, opac); U(u_p, s_prog_p, pag); U(u_tv, s_prog_tv, plano);
    U(u_l, s_prog_l, p); U(u_l, s_prog_l, v); U(u_l, s_prog_l, a); U(u_l, s_prog_l, b); U(u_l, s_prog_l, e);
    U(u_tv, s_prog_tv, p); U(u_tv, s_prog_tv, v); U(u_tv, s_prog_tv, lugar); U(u_tv, s_prog_tv, forma);
    U(u_tv, s_prog_tv, s); U(u_tv, s_prog_tv, srgb); U(u_tv, s_prog_tv, recorte);
    U(u_h, s_prog_h, p); U(u_h, s_prog_h, v); U(u_h, s_prog_h, giro); U(u_h, s_prog_h, cx); U(u_h, s_prog_h, rec);
    U(u_h, s_prog_h, pos); U(u_h, s_prog_h, s); U(u_h, s_prog_h, srgb); U(u_h, s_prog_h, opac); U(u_h, s_prog_h, anel);
#undef U
    if (!g_aj.apresentou) M.aba = 0;   /* a primeira vez comeca pelos tres passos */
    glGenVertexArrays(1, &s_vao);
    glGenTextures(1, &s_tex_hud);
    glBindTexture(GL_TEXTURE_2D, s_tex_hud);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenTextures(1, &s_tex);
    glBindTexture(GL_TEXTURE_2D, s_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    s_tem_tela = tela_iniciar(vm, (int)LW, (int)LH, 1.5f) == 0;
    LOGI("menu: %s; lingua do Quest %s; passthrough %s", s_tem_tela ? "pronto" : "SEM PINCEL", s_lingua_quest,
         passthrough ? "sim" : "nao");
}

int menu_pronto(void) { return s_tem_tela; }
int menu_visivel(void) { return s_tem_tela && (atomic_load(&g_menu_aberto) || s_opac > 0.01f); }   /* conta enquanto some */
int menu_queda(void) { return s_queda; }   /* a ultima imagem fica, escurecida, com um aviso pequeno */
int menu_quarto(void) { return menu_visivel() && !s_queda && !s_vivo && s_pass_ok && g_aj.ambiente && M.modo != MODO_TV; }
static float s_hud_opac, s_dbg_opac;
int menu_animando(void)
{
    const int aberto = atomic_load(&g_menu_aberto);
    return (aberto ? s_opac < 0.99f || agora_ms() - s_mexeu_ms < 200 : s_opac > 0.01f) || (s_hud_opac > 0.01f && s_hud_opac < 0.99f) || entrada_segura() > 0;
}

/* -- o aviso por cima do jogo ----------------------------------------------------------------
 * Um cartao so, embaixo do centro: a queda da conexao, um recado, a bateria, as dicas; e o sinalzinho de conexao instavel.
 * As informacoes tecnicas ficam em outro cartao, em cima a esquerda. So se redesenha quando o texto muda. */
#define HW 900.0f
#define HH 330.0f
#define HP 112.0f                /* a faixa do cartao de baixo; as medidas ficam depois dela */
enum { H_NADA, H_QUEDA, H_RECADO, H_BATERIA, H_DICA1, H_DICA2, H_SINAL };
static int s_hud_tipo;           /* o que esta no cartao (continua la enquanto some) */
static double s_dica_ms, s_bat_ms, s_instavel_ms = -1e9;

static void hud_desenho(int tipo)
{
    const int cabo = rede_no_cabo();
    tela_limpar();
    if (tipo == H_SINAL) {   /* so o sinal, pequeno, que nao tira ninguem do jogo */
        tela_circulo(HW / 2, HP / 2, 34, 0xc0161920u, 0);
        icone_caminho(HW / 2, HP / 2, cabo, 1, 0xffffb454u);
    } else if (tipo) {
        char a[160] = "", b[160] = "";
        if (tipo == H_QUEDA) {
            snprintf(a, sizeof a, "%s", T(s_queda & 1 ? T_Q_ESPERA : T_Q_CAIU2));
            if (s_queda > 2) snprintf(b, sizeof b, "%s", T(s_queda == 3 ? T_Q_DUAL : T_Q_DEMORA));
        } else if (tipo == H_RECADO) snprintf(a, sizeof a, "%s", T(s_recado.t));
        else if (tipo == H_BATERIA) snprintf(a, sizeof a, "%s: %d%%", T(T_BAT_BAIXA), bateria());
        else snprintf(a, sizeof a, "%s", T(tipo == H_DICA1 ? T_DICA1 : T_DICA2));
        const float ic = tipo == H_QUEDA ? 56 : 0, wa = tela_medir(a, 27, 2), wb = b[0] ? tela_medir(b, 20, 0) : 0;
        float w = (wa > wb ? wa : wb) + 64 + ic;
        if (w > HW) w = HW;
        const float x = (HW - w) / 2, h = b[0] ? 96 : 68, y = (HP - h) / 2;
        tela_retangulo(x, y, w, h, h / 2 > 34 ? 26 : h / 2, 0xd8161920u);
        if (ic > 0) icone_caminho(x + 50, y + h / 2, cabo, 1, s_queda & 1 ? C_VI : 0xffffb454u);
        tela_texto(a, x + ic + (w - ic) / 2, y + (b[0] ? 42 : 43), 27, 2, C_BRANCO, 1);
        if (b[0]) tela_texto(b, x + ic + (w - ic) / 2, y + 74, 20, 0, C_SUAVE, 1);
    }
    if (g_aj.debug) {
        const int b = bateria();
        char l[5][120];
        snprintf(l[0], 120, "%.0f fps   screen %.0f / %.0f Hz   PS5 sends %.0f", (double)g_stat[0], (double)g_info.tela, (double)g_stat[3], (double)g_info.chegam);
        snprintf(l[1], 120, "delay %.0f ms   round trip %.1f   decode %.1f   worst %.0f", (double)g_stat[1], (double)g_stat[2], (double)g_info.abrir, (double)g_info.pior);
        snprintf(l[2], 120, "video %d x %d %s   %.0f / %d Mbps", video_largura(), video_altura(), video_e_hevc() ? "HEVC" : "H.264", (double)g_info.mbps, video_kbps() / 1000);
        snprintf(l[3], 120, "eye %d x %d   GPU %.1f ms", g_info.w, g_info.h, (double)g_info.gpu);
        snprintf(l[4], 120, "%s   %s   battery %d%%", cabo ? "USB" : "Wi-Fi", g_modelo.nome, b < 0 ? 0 : b);
        tela_retangulo(0, HP + 4, 640, 200, 16, 0xb0161920u);
        for (int i = 0; i < 5; i++) tela_texto(l[i], 24, HP + 42 + 36 * (float)i, 23, i ? 0 : 2, i ? C_SUAVE : C_BRANCO, 0);
    }
    tela_enviar_parte(s_tex_hud, HW, HH);
}

static float anda(float v, float alvo_, float dt, float ms) { const float r = v + (alvo_ - v) * (1.0f - expf(-dt / ms)); return fabsf(r - alvo_) < 0.01f ? alvo_ : r; }

static void hud_quadro(double agora, float dt, int aberto)
{
    static int avisou = 100;     /* a ultima carga avisada */
    const int b = bateria(), painel = aberto && M.modo != MODO_MINI;
    if (carregando() || b > 20) avisou = 100;
    else if (b >= 0 && ((b <= 15 && avisou > 15) || (b <= 5 && avisou > 5))) { avisou = b; s_bat_ms = agora; }
    int quer = H_NADA;
    if (painel) quer = H_NADA;
    else if (s_queda && agora - s_sem_vivo_ms > 600) quer = H_QUEDA;
    else if (recado_vivo()) quer = H_RECADO;
    else if (s_bat_ms > 0 && agora - s_bat_ms < 6000) quer = H_BATERIA;
    else if (s_vivo && s_dica_ms > 0 && !aberto && agora > s_dica_ms + 1500 && agora < s_dica_ms + 7000) quer = H_DICA1;
    else if (s_vivo && s_dica_ms > 0 && !aberto && g_aj.sessoes <= 5 && agora > s_dica_ms + 7600 && agora < s_dica_ms + 13000) quer = H_DICA2;
    else if (s_vivo && agora - s_instavel_ms < 3000) quer = H_SINAL;
    if (quer && (s_hud_tipo == H_NADA || s_hud_opac < 0.02f)) s_hud_tipo = quer;
    s_hud_opac = anda(s_hud_opac, quer && quer == s_hud_tipo ? 1 : 0, dt, 90);
    if (s_hud_opac <= 0 && !quer) s_hud_tipo = H_NADA;
    s_dbg_opac = anda(s_dbg_opac, g_aj.debug && s_vivo && !painel ? 1 : 0, dt, 90);
    /* o que muda o desenho */
    static struct { int tipo, queda, recado, debug, bat, cabo, pt_, w, h, kbps; float st[4]; info_t inf; } antes, r;
    memset(&r, 0, sizeof r);
    r.tipo = s_hud_tipo; r.queda = s_hud_tipo == H_QUEDA ? s_queda : 0; r.recado = s_hud_tipo == H_RECADO ? s_recado.t : 0; r.debug = g_aj.debug; r.pt_ = pt(); r.cabo = rede_no_cabo();
    r.bat = s_hud_tipo == H_BATERIA || g_aj.debug ? b : 0;
    if (s_dbg_opac > 0) { r.w = video_largura(); r.h = video_altura(); r.kbps = video_kbps(); memcpy(r.st, g_stat, sizeof r.st); r.inf = g_info; }
    if (s_hud_tipo == H_QUEDA && !s_queda) return;   /* ja voltou: some com o texto que tinha */
    if ((s_hud_tipo || s_dbg_opac > 0) && memcmp(&r, &antes, sizeof r)) { antes = r; hud_desenho(s_hud_tipo); }
}

static void cartao(const float p[16], const float v[16], const float pos[3], const float q[4], float x, float y, float w, float h, const float rec[4], float opac, float anel)
{
    glUseProgram(s_prog_h);
    glUniformMatrix4fv(u_h.p, 1, GL_FALSE, p);
    glUniformMatrix4fv(u_h.v, 1, GL_FALSE, v);
    glUniform3fv(u_h.pos, 1, pos);
    glUniform4fv(u_h.giro, 1, q);
    glUniform4f(u_h.cx, x, y, w, h);
    glUniform4fv(u_h.rec, 1, rec);
    glUniform1i(u_h.s, 0);
    glUniform1f(u_h.srgb, g_saida_srgb ? 1.0f : 0.0f);
    glUniform1f(u_h.opac, opac);
    glUniform1f(u_h.anel, anel);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void hud_desenhar(const float p[16], const float v[16], const float cab_pos[3], const float cab_q[4])
{
    const float seg = entrada_segura(), m = 0.00105f;   /* metros por unidade, a 1,3 m */
    if (!s_tem_tela || (s_hud_opac <= 0 && s_dbg_opac <= 0 && seg <= 0)) return;
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(s_vao);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_tex_hud);
    if (s_hud_opac > 0) {
        const int sinal = s_hud_tipo == H_SINAL;
        const float u0 = sinal ? 0.45f : 0, u1 = sinal ? 0.55f : 1;
        cartao(p, v, cab_pos, cab_q, sinal ? 0.34f : 0, sinal ? 0.26f : -0.38f, HW * (u1 - u0) * m, HP * m, (const float[4]){u0, 0, u1, HP / HH}, s_hud_opac, 0);
    }
    if (s_dbg_opac > 0)
        cartao(p, v, cab_pos, cab_q, -0.16f, 0.36f, 640 * 0.0009f, (HH - HP) * 0.0009f, (const float[4]){0, HP / HH, 640 / HW, 1}, s_dbg_opac, 0);
    if (seg > 0) cartao(p, v, cab_pos, cab_q, 0, -0.10f, 0.13f, 0.13f, (const float[4]){0, 0, 0, 0}, 1, seg);
    glDisable(GL_BLEND);
}

/* a rede engasgou: imagem parada E o PS5 calado. So a imagem parada e o jogo carregando, e nao e aviso. */
static void vigiar_conexao(double agora)
{
    static double prova_de, liso_de, espera = 60000;
    static int engasgos, contou;
    pthread_mutex_lock(&g_ps5.trava);
    const double calado = agora - g_ps5.eco_ms;
    pthread_mutex_unlock(&g_ps5.trava);
    const int ruim = s_vivo && desenho_silencio(agora) > 150 && calado > 120;
    if (!ruim) contou = 0;
    else {
        s_instavel_ms = agora;
        if (!contou) {
            contou = 1;
            if (agora - prova_de > 20000) { prova_de = agora; engasgos = 0; }
            engasgos++;
        }
        liso_de = agora;
    }
    if (!s_vivo) { liso_de = agora; return; }
    if (g_aj.qual || rede_no_cabo()) return;
    if (engasgos >= 3 && s_corte < 2) {
        if (s_corte && espera < 480000) espera *= 2;
        s_corte++;
        engasgos = 0;
        LOGW("qualidade automatica: conexao engasgando; %d kbps", ajuste_kbps());
        video_mandar_kbps(ajuste_kbps());
    } else if (s_corte && agora - liso_de > espera) {
        s_corte--;
        liso_de = agora;
        espera = espera < 480000 ? espera * 2 : espera;   /* se engasgar de novo nela, demora mais para tentar */
        LOGI("qualidade automatica: conexao lisa; volta para %d kbps", ajuste_kbps());
        video_mandar_kbps(ajuste_kbps());
    }
}

/* o teste acabou: a qualidade automatica passa a partir do que coube, com folga */
static void teste_acabou(void)
{
    const float cabe = g_teste.mbps * 1000.0f * (g_teste.cabo ? 0.6f : 0.5f);
    const int *op = g_teste.cabo ? CABO : WIFI;
    int i = 3;
    while (i > 0 && (float)op[i] > cabe) i--;
    if (!g_teste.cabo && g_teste.buraco > 100 && i > 0) i--;   /* muita banda, mas com pausas: um passo a menos */
    if (g_teste.cabo) g_aj.teto_cabo = op[i];
    else g_aj.teto_wifi = op[i];
    g_aj.qual = s_corte = 0;
    ajustes_gravar();
    video_mandar_kbps(ajuste_kbps());
    recado(T_TESTE_FEITO);
    som_bip(3);
}

/* uma vez por quadro: o laser, os cliques e, se algo mudou, um desenho novo */
void menu_quadro(const float cab_pos[3], const float cab_q[4], const float mira_p[2][3], const float mira_q[2][4],
                 const int mira_ok[2], const float gat[2], int botao_menu, int vivo, int ps5, const char *ip, const char *ip5)
{
    if (!s_tem_tela) return;
    memcpy(s_cab_pos, cab_pos, 12);
    memcpy(s_cabeca, cab_q, 16);
    snprintf(s_ip, sizeof s_ip, "%s", ip);
    snprintf(s_ip5, sizeof s_ip5, "%s", ip5);
    s_ps5 = ps5;
    const double agora = agora_ms();
    static double antes_ms;
    const float dt = antes_ms > 0 && agora - antes_ms < 100 ? (float)(agora - antes_ms) : 11.0f;
    /* o headset voltou para a cabeca: a espera pela imagem conta de novo, e o jogo continua de onde estava */
    if (antes_ms > 0 && agora - antes_ms > 1000 && s_sem_vivo_ms > 0) s_sem_vivo_ms += agora - antes_ms;
    antes_ms = agora;
    if (entrada_recentrou()) { recado(T_RECENTRADO); som_bip(3); s_colocar = 1; }
    if (g_teste.estado == 2 && s_teste_antes == 1) teste_acabou();
    if (g_teste.estado == 3 && s_teste_antes == 1) recado(T_TESTE_NAO);
    s_teste_antes = g_teste.estado;
    if (biblio_ligada() && !g_aj.apresentou) {   /* a primeira vez que os dois se acharam: direto para os jogos */
        g_aj.apresentou = 1;
        ajustes_gravar();
        M.aba = 1;
        s_mexeu_ms = agora;
        som_bip(3);
    }
    const int antes_aberto = atomic_load(&g_menu_aberto);
    int aberto = antes_aberto;
    char no_ps5[16];
    pthread_mutex_lock(&g_bib.trava);
    const int est = g_bib.estado, ja_aberto = M.abrindo[0] && !strcmp(g_bib.aberto, M.abrindo);
    memcpy(no_ps5, g_bib.aberto, 16);
    pthread_mutex_unlock(&g_bib.trava);
    if (strcmp(no_ps5, s_jogo) && (no_ps5[0] || !vivo)) memcpy(s_jogo, no_ps5, 16);
    if (vivo && !s_vivo) {   /* o jogo comecou a chegar: o menu sai da frente */
        if (!s_queda) {   /* voltar de uma queda nao e outra sessao, nem fecha o que a pessoa abriu */
            if (s_carregando && s_opac > 0.5f) s_solta = 0.001f;
            aberto = 0;
            M.abrindo[0] = 0;
            g_aj.sessoes++;
            s_dica_ms = g_aj.dicas ? agora : 0;
            ajustes_gravar();
            som_bip(3);
        }
    }
    if (!vivo && s_vivo) {   /* a imagem parou: o jogo fechou, ou a conexao caiu */
        M.dispensou = 0;
        s_sem_vivo_ms = agora;
        memcpy(s_jogava, no_ps5, 16);
    }
    s_vivo = vivo;
    ligar_quadro(agora, no_ps5, antes_aberto);
    relato_quadro(no_ps5);
    vigiar_conexao(agora);
    historico(agora, vivo);
    if (vivo && s_jogo[0] && M.aba == 0 && M.modo == MODO_CHEIO && atomic_load(&g_menu_aberto)) biblio_pedir_fundo(s_jogo);
    /* A imagem deste jogo ja estava chegando e parou: a ultima fica na tela, escurecida, com um aviso pequeno. Fechou ou
     * trocou de jogo, ou passou um minuto sem o PS5: ai sim, o menu. */
    if (!vivo && strcmp(s_jogava, no_ps5)) s_jogava[0] = 0;
    const double parou = vivo || s_sem_vivo_ms <= 0 ? 0 : agora - s_sem_vivo_ms;
    if (!vivo && !ps5 && parou > 60000) s_jogava[0] = 0;
    s_queda = vivo || !s_jogava[0] ? 0 : (!ps5 && parou > 1500 ? 2 : 1) + (parou > 15000 ? 2 : 0);
    if (botao_menu) {
        if (vivo || s_queda) {
            aberto = !aberto;
            if (aberto) { M.modo = MODO_MINI; M.ajustes = 0; }   /* no jogo, o botao abre o resumido */
        } else if (M.modo == MODO_TV) M.modo = MODO_CHEIO;
        s_colocar = 1;
    }
    if (!vivo && !s_queda) {
        if (!aberto || M.modo == MODO_MINI) { M.modo = MODO_CHEIO; s_colocar = 1; }
        aberto = 1;
    }
    if (aberto && !antes_aberto) s_colocar = 1;
    if (M.modo == MODO_TV && !tv_pode()) M.modo = s_vivo || s_queda ? MODO_MINI : MODO_CHEIO;
    atomic_store(&g_menu_aberto, aberto);
    atomic_store(&g_tv_quer, aberto && M.modo == MODO_TV);
    if (aberto) { s_solta = 0; s_opac = anda(s_opac, 1, dt, 70); }
    else if (s_solta > 0) {   /* a capa cresce e se desfaz na imagem do jogo, em ~0,7 s */
        s_solta += dt / 700.0f;
        s_opac = s_solta < 1 ? 1.0f - s_solta * s_solta : 0;
        if (s_solta >= 1) s_solta = 0;
    } else s_opac = anda(s_opac, 0, dt, 55);
    hud_quadro(agora, dt, aberto);
    if (!aberto) {
        s_laser.tem = 0;
        s_cursor[2] = 0;
        s_pega.mao = -1;
        if (s_vol_mao >= 0) { s_vol_mao = -1; ajustes_gravar(); }
        s_gat_antes[0] = gat[0];
        s_gat_antes[1] = gat[1];
        s_carregando = 0;
        return;
    }
    if (s_colocar) colocar_agora();
    if (!vivo && !s_queda && g_aj.sessoes >= 5 && !g_aj.lembrete && M.aba == 1) M.lembrete = 1;

    /* o carregando: pediu um jogo e a imagem ainda nao chegou */
    const double desde = agora - M.clique_ms;
    const int pedido = M.abrindo[0] && !vivo && M.modo == MODO_CHEIO && (est == 1 || ja_aberto) && desde < 180000;
    /* Jogo aberto no PS5 e a imagem nao chega (carregando, trocando de modo, ainda fora do VR): em vez do menu, a
     * arte do jogo. Espera 2 s sem imagem antes (ao fechar o jogo a imagem para um pouco antes de o PS5 avisar),
     * e sai dali pelo botao Menu ate a imagem voltar ou o jogo mudar. */
    static char s_no_ps5_antes[16];
    if (strcmp(s_no_ps5_antes, no_ps5)) { memcpy(s_no_ps5_antes, no_ps5, 16); M.dispensou = 0; }
    if (vivo) { M.dispensou = 0; s_sem_vivo_ms = 0; }
    else if (s_sem_vivo_ms == 0) s_sem_vivo_ms = agora;
    const int aberto_sem_imagem = !pedido && !vivo && M.modo == MODO_CHEIO && no_ps5[0] && !M.dispensou && !M.lembrete &&
                                  agora - s_sem_vivo_ms > 2000;
    s_carregando = !s_queda && (pedido || aberto_sem_imagem);
    s_sem_imagem = pedido && ja_aberto && desde > 60000;
    snprintf(M.espera, sizeof M.espera, "%s", pedido ? M.abrindo : aberto_sem_imagem ? no_ps5 : "");
    if (s_carregando) biblio_pedir_fundo(M.espera);

    /* a mao que apertou o gatilho por ultimo e a do laser */
    for (int m = 0; m < 2; m++)
        if (mira_ok[m] && gat[m] > 0.55f && s_gat_antes[m] <= 0.55f && m != s_mao_ativa) { s_mao_ativa = m; s_gat_antes[m] = gat[m]; }
    const int m = mira_ok[s_mao_ativa] ? s_mao_ativa : mira_ok[!s_mao_ativa] ? !s_mao_ativa : -1;
    int ht = 0, ha = 0, hb = 0, barra_aberta = 0;
    if (s_vol_mao >= 0 && s_vol_mao != m) { s_vol_mao = -1; ajustes_gravar(); }   /* trocou de mao, ou o controle sumiu */
    s_cursor[2] = 0;
    s_laser.tem = 0;
    const geo_t g = geo();
    if (m >= 0) {
        const float fr[3] = {0, 0, -1};
        float d[3], x, y, t = 3;
        girar(mira_q[m], fr, d);
        const int acertou = acertar(&g, mira_p[m], d, &x, &y, &t);
        memcpy(s_laser.a, mira_p[m], 12);
        for (int i = 0; i < 3; i++) s_laser.b[i] = mira_p[m][i] + d[i] * (acertou ? t : 3.0f);
        s_laser.tem = 1;
        if (s_pega.mao == m) {   /* levando o painel: ele segue o raio; o analogico da mesma mao afasta ou aproxima */
            float ang, alt, eixo[2] = {0, 0};
            entrada_analogico(m, eixo);
            if (fabsf(eixo[1]) > 0.25f) {
                s_raio += eixo[1] * 1.2f * (float)(agora - s_pega.antes_ms) / 1000.0f;
                s_raio = s_raio < 0.8f ? 0.8f : s_raio > 3.0f ? 3.0f : s_raio;
            }
            s_pega.antes_ms = agora;
            if (raio_em_volta(mira_p[m], d, &ang, &alt)) {
                float h = alt - s_pega.alt - s_cab_pos[1];
                h = h < -1.0f ? -1.0f : h > 1.0f ? 1.0f : h;
                s_lugar[3] = ang - s_pega.ang;
                s_lugar[1] = s_cab_pos[1] + h;
            }
            if (gat[m] < 0.35f) {   /* soltou: fica onde esta, e a altura e a distancia sao lembradas */
                s_pega.mao = -1;
                g_aj.pos_alt = (int)lroundf((s_lugar[1] - s_cab_pos[1]) * 100.0f);
                g_aj.pos_dist = (int)lroundf(s_raio * 100.0f);
                ajustes_gravar();
            }
            ht = A_PEGAR;
        } else if (s_vol_mao == m) {   /* arrastando o volume: vale mesmo se o laser sair da barra */
            if (acertou) {
                s_cursor[0] = x / g.lw;
                s_cursor[1] = y / g.lh;
                s_cursor[2] = 1;
                volume_em(x);
            }
            if (gat[m] < 0.35f) { s_vol_mao = -1; ajustes_gravar(); }
            ht = A_VOLUME;
        } else if (acertou) {
            s_cursor[0] = x / g.lw;
            s_cursor[1] = y / g.lh;
            s_cursor[2] = 1;
            const alvo_t *a = alvo_em(x, y);
            if (a) { ht = a->tipo; ha = a->a; hb = a->b; }
            barra_aberta = na_barra(x, y);
            if (a && a->tipo != A_NADA && (ht != M.hover_tipo || ha != M.hover_a || hb != M.hover_b)) {
                som_bip(1);
                entrada_toque(m, 0.12f);
            }
            if (gat[m] > 0.55f && s_gat_antes[m] <= 0.55f && a && a->tipo == A_PEGAR) {
                float ang, alt;
                if (raio_em_volta(mira_p[m], d, &ang, &alt)) {
                    s_pega.mao = m;
                    s_pega.ang = ang - s_lugar[3];
                    s_pega.alt = alt - s_lugar[1];
                    s_pega.antes_ms = agora_ms();
                }
            } else if (gat[m] > 0.55f && s_gat_antes[m] <= 0.55f && a && a->tipo == A_VOLUME) { s_vol_mao = m; volume_em(x); }
            else if (gat[m] > 0.55f && s_gat_antes[m] <= 0.55f && a) clicar(a);
        }
    }
    s_gat_antes[0] = gat[0];
    s_gat_antes[1] = gat[1];
    M.hover_tipo = ht;
    M.hover_a = ha;
    M.hover_b = hb;
    M.barra_aberta = barra_aberta || M.modo == MODO_TV;   /* na tela do PS5 a barra fica aberta: e o jeito de sair */

    retrato_t r;
    memset(&r, 0, sizeof r);
    r.aba = M.aba; r.sec = M.sec; r.pagina = M.pagina; r.lembrete = M.lembrete;
    r.ht = ht; r.ha = ha; r.hb = hb; r.barra = M.barra_aberta; r.vivo = vivo; r.ps5 = ps5;
    r.bib = biblio_ligada(); r.ambiente = g_aj.ambiente; r.pt_ = pt();
    r.modo = M.modo; r.carregando = s_carregando; r.sem_imagem = s_sem_imagem; r.queda = s_queda;
    r.teste = g_teste.estado; r.novo = (int)g_bib.app_novo; r.recado = recado_vivo() ? s_recado.t : 0; r.cabo = rede_no_cabo();
    r.ajustes = M.ajustes; r.tv = tv_pode();
    r.bateria = atomic_load(&g_bateria);
    pthread_mutex_lock(&g_bib.trava);
    r.n = g_bib.n; r.est = g_bib.estado; r.lista = g_bib.versao_lista; r.res = g_bib.resultado;
    r.fundo = g_bib.fundo_versao;
    memcpy(r.aberto, g_bib.aberto, 16);
    pthread_mutex_unlock(&g_bib.trava);
    memcpy(r.abrindo, M.abrindo, 16);
    memcpy(r.espera, M.espera, 16);
    r.meta = s_meta_versao;
    memcpy(r.ip, s_ip, sizeof r.ip);
    memcpy(r.ip5, s_ip5, sizeof r.ip5);
    r.aj = g_aj;
    if (M.aba == 0 || M.modo == MODO_MINI) {
        r.stat[3] = (int)g_stat[3];
        r.stat[4] = video_largura();
        r.stat[5] = video_altura();
        r.stat[6] = video_kbps();
    }
    if (s_vivo && (M.modo == MODO_MINI || M.aba == 0)) r.hist = s_nhist;   /* os numeros mudam uma vez por segundo */
    r.rel[0] = R.janela;
    r.rel[1] = R.folha;
    r.rel[2] = R.mudou;
    if (M.aba == 0) {
        r.stat[7] = g_info.w;
        r.atu[0] = U.janela;
        r.atu[1] = U.envia_ms > 0 ? 1 + (int)((U.envia_ms - agora) / 1000.0 + 0.999) : 0;
        r.atu[2] = U.ligando_ms > 0;
        r.atu[3] = (int)atomic_load(&g_atu.ps5);
        r.atu[4] = atomic_load(&g_atu.baixa);
        r.atu[5] = atomic_load(&g_atu.conferiu);
        r.atu[6] = atomic_load(&g_atu.ip_digitado);
        r.atu[7] = ps5_velho();
        memcpy(r.digitos, U.ip, sizeof r.digitos);
    }
    if (s_forcar || memcmp(&r, &s_antes, sizeof r)) {
        s_antes = r;
        s_forcar = 0;
        desenhar_tudo();
    }
}

static void cilindro(GLint lugar, GLint forma, const geo_t *g, float alto_uni)
{
    glUniform4f(lugar, s_lugar[0], s_lugar[1], s_lugar[2], s_lugar[3] + g->yaw);
    glUniform4f(forma, RAIO, g->larg_m / RAIO, g->larg_m * alto_uni / g->lw, s_lugar[1] + g->topo);
}

/* um olho: p projecao, v vista (mundo -> olho), olho = posicao do olho no mundo */
void menu_desenhar(const float p[16], const float v[16], const float olho[3])
{
    if (!menu_visivel()) return;
    const geo_t g = geo_vista();
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(s_vao);
    glUseProgram(s_prog_p);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_tex);
    glUniform1i(u_p.s, 0);
    glUniformMatrix4fv(u_p.p, 1, GL_FALSE, p);
    glUniformMatrix4fv(u_p.v, 1, GL_FALSE, v);
    cilindro(u_p.lugar, u_p.forma, &g, g.lh);
    glUniform1f(u_p.plano, g_aj.plano ? 1.0f : 0.0f);
    glUniform3f(u_p.cursor, s_cursor[0], s_cursor[1], s_cursor[2]);
    glUniform1f(u_p.srgb, g_saida_srgb ? 1.0f : 0.0f);
    glUniform2f(u_p.tam, g.lw, g.lh);
    glUniform2f(u_p.escala, g.lw / LW, g.lh / LH);
    glUniform4fv(u_p.anim, 1, M.modo == MODO_CHEIO ? s_anim : (const float[4]){0, 0, 0, 0});
    const double pg = (agora_ms() - s_mexeu_ms) / 180.0;
    glUniform1f(u_p.pag, pg < 1 && M.modo == MODO_CHEIO && !s_carregando ? (float)pg : 1.0f);
    glUniform1f(u_p.opac, s_opac);
    glUniform1f(u_p.tempo, (float)fmod(agora_ms() / 1000.0, 1000.0));
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 2 * (COLUNAS + 1));
    if (M.modo == MODO_TV && s_opac > 0.98f) {   /* a imagem da TV por cima da moldura */
        static unsigned tex;
        static float rec[2] = {1, 1};
        static double feito;
        if (agora_ms() - feito > 1) { tex = tv_textura(rec); feito = agora_ms(); }   /* uma vez por quadro (dois olhos) */
        if (tex) {
            glDisable(GL_BLEND);
            glUseProgram(s_prog_tv);
            glBindTexture(GL_TEXTURE_EXTERNAL_OES, tex);
            glUniform1i(u_tv.s, 0);
            glUniformMatrix4fv(u_tv.p, 1, GL_FALSE, p);
            glUniformMatrix4fv(u_tv.v, 1, GL_FALSE, v);
            cilindro(u_tv.lugar, u_tv.forma, &g, TV_H);
            glUniform1f(u_tv.plano, g_aj.plano ? 1.0f : 0.0f);
            glUniform1f(u_tv.srgb, g_saida_srgb ? 1.0f : 0.0f);
            glUniform2f(u_tv.recorte, rec[0], rec[1]);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 2 * (COLUNAS + 1));
            glEnable(GL_BLEND);
            glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        }
    }
    if (s_laser.tem) {
        glUseProgram(s_prog_l);
        glUniformMatrix4fv(u_l.p, 1, GL_FALSE, p);
        glUniformMatrix4fv(u_l.v, 1, GL_FALSE, v);
        glUniform3fv(u_l.a, 1, s_laser.a);
        glUniform3fv(u_l.b, 1, s_laser.b);
        glUniform3fv(u_l.e, 1, olho);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    glDisable(GL_BLEND);
}
