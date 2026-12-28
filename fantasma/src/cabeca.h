/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
 * A cabeca e os controles do Quest, recebidos pela porta 47360 dele.
 * Pacote de 80 bytes, little endian:
 *   0 "FAN1"  4 seq u32  8 sessao u32  12 bits u16 (1 giro, 2 posicao)
 *   14 centralizar u16 (conta os pedidos)  16 relogio de quem envia, us u64
 *   24 posicao f32x3  36 giro f32x4 (x,y,z,w)  52 velocidade f32x3
 *   64 velocidade de giro f32x3 (rad/s)  76 distancia entre os olhos f32 (m)
 * Cada controle, no mesmo ritmo, 80 bytes:
 *   0 "FANC"  4 seq u32  8 sessao u32  12 u16 (1 rastreado, 2 ligado, 4 direito)
 *   14 botoes u8, toques u8 (1 gatilho, 2 aperto, 4 A/X, 8 B/Y, 16 analogico, 32 menu)
 *   16 relogio  24 posicao  36 giro da mira  52 velocidade  64 velocidade de giro
 *   76 gatilho u8, aperto u8, analogico x u8, y u8 (128 = centro, para baixo cresce)
 * O campo de visao do Quest, de vez em quando, 80 bytes: "FANV", 24 tangentes do olho
 *   esquerdo f32x4 (fora, dentro, cima, baixo; o direito e o espelho), 40 forca do centro f32,
 *   44 curva f32 (0 a do jogo, 1 nenhuma, 2 a nossa medida)
 * The player's bare hands, once per Quest frame while at least one is seen, 80 bytes:
 *   0 "FANP"  4 seq u32  8 session u32  12 u16 (1 left palm seen, 2 right palm seen)
 *   16 clock  24 left palm f32x3  36 right palm f32x3 (m, same space as the head)
 * Resposta de 16 bytes: "FANR", seq, sessao, recebidos. */
#pragma once
#include "fantasma.h"

#define CAB_PORTA 47360
#define CAB_BYTES 80

typedef struct {
    uint64_t recebidos, recusados, perdidos;
    uint32_t sessao;                 /* 0 = nenhum Quest ainda */
    uint16_t centralizar;
    uint32_t maior_vao_us;           /* maior intervalo entre pacotes desde a ultima leitura */
    int viva;                        /* chegou algo no ultimo meio segundo */
} cab_estado;

typedef struct { float tan[4], centro, curva; } cab_visao;
void cab_ver_visao(cab_visao *o);                      /* antes de o Quest dizer: a do Quest 2 */
int  cab_por_visao(const uint8_t *b, size_t n);        /* 1 = aceito */
int  cab_pacote(const uint8_t *b, size_t n, uint64_t agora_us, uint8_t resposta[16]); /* 1 = aceito */
int  cab_pose(uint64_t t_us, fan_pose *o);             /* para fan_set_cabeca; 0 = nenhum Quest ainda */
int  cab_avisar_centro(void);                          /* 1 = a pessoa centralizou no Quest e o jogo ainda nao soube (uma vez por pedido) */
uint32_t cab_centre_count(void);                       /* how many times the centre moved: the space of cab_pose changed */
void cab_centrar(void);                                /* onde a pessoa esta agora vira o centro do jogo */
void cab_volta(float pos[3], float quat[4]);           /* do espaco do jogo para o do Quest */
void cab_ler(cab_estado *o);
int  cab_controle(const uint8_t *b, size_t n, uint64_t agora_us);   /* 1 = aceito */
int  cab_controle_at(int lado, uint64_t t_us, fan_controle *o);      /* para fan_set_controles */
int  cab_palms(const uint8_t *b, size_t n, uint64_t agora_us);      /* 1 = accepted */
int  cab_palm_at(int side, float pos[3]);              /* 1 = seen in the last 150 ms; in the game's space, like cab_pose */
/* Liga para a ponte; o arquivo tem so o IP do PC, e e relido a cada tentativa. 0 = ok. */
uint32_t cab_seq(void);                                /* o pacote da ultima pose entregue */
/* O pacote da pose que um quadro usou de fato (achada pela rotacao que o jogo devolveu na camada). */
uint32_t cab_seq_do_quadro(const float quat_jogo[4]);
void cab_conferir_camada(uint64_t previsto, const float quat_jogo[4], const float pos_jogo[3]);
/* Conta a ponte de onde o quadro foi desenhado. 64 bytes: "FANQ", quadro u32,
 * seq u32, vibracao esquerda u8 e direita u8, formato u8, inteira u8 (modo hardware: 1 = um quadro por imagem da TV), posicao f32x3, giro f32x4, tangentes do olho esquerdo f32x4, 0.
 * Formato 0: cada olho em 960x960 na TV, por igual. 1 + 100k: 960x1020, e a distancia ao centro
 * de cada lado, de 0 a 1, esta gravada em d(1+k)/(1+kd). */
void cab_quadro(const fan_quadro *q);
int  cab_rede_iniciar(const char *arquivo);
void cab_rede_ip(uint32_t ip);                         /* o Quest mudou de endereco */
int  cab_rede_iniciar_ip(uint32_t ip);                 /* o mesmo, com o endereco pronto (ordem da rede) */
