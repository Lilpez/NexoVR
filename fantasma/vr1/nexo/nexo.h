/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 LPZ (NexoVR) and the authors credited below and in CREDITS.md. Additional terms: see NOTICE.md
 * A juncao: dentro de um jogo de PS VR1, o agente do Ghost VR fala com o NexoVR no lugar do PS VR2. */
#pragma once
#include "vr2.h"
void nexo_iniciar(void);                       /* na entrada do jogo: as respostas do NexoVR e a rede */
int nexo_fila(void);                           /* a nossa fila de contas na placa; 0 = pronta */
void nexo_visao(float tan[4], float *centro);  /* o que o Quest mostra: fora, dentro, cima, baixo do olho esquerdo */
int nexo_palm(int hand, float pos[3]);         /* a bare hand's palm as the Quest sees it (0 left, 1 right), in tracker space; 0 = not seen */
u32 nexo_centre_count(void);                   /* changes when tracker space itself moved (the Quest centred anew) */
void nexo_recentrar(void);                     /* a pessoa centralizou no Quest */
void *nexo_memoria(size_t n);                  /* memoria que o processador le depressa; 0 = nao ha */
int nexo_vez(void);                            /* este quadro vai ao Quest? */
/* os olhos montados em t vao ao Quest; pos e rot = de onde foram desenhados */
int nexo_enviar(const struct compose_target *t, const struct eye_window w[2], const float pos[3], const float rot[4]);
