/* Parowiec pasażerski „Lake Empress” przy północnym nabrzeżu mola: jedna ramka kx_level i jedna macierz, więc może stać i płynąć. */
#ifndef STATEK_H
#define STATEK_H
#include "miasto.h"
#include "kx_level.h"
void stk_levels(void);                 /* po kol_plan: podłogi, ściany i relingi */
void stk_update(void);
void stk_draw(void);
void stk_reset(void);                  /* nowa mapa: załoga i pasażerowie przyjdą od nowa */
int stk_frame(void);                   /* ramka kx_level statku, 0 = brak */
int stk_aboard(void);                  /* 1 = gracz na pokładzie, 2 = pod dachem */
void stk_place(float x, float z, float yaw, int moored); /* ustawia statek; moored: trap i cumy na miejscu */
void stk_steer(float x, float z, float yaw); /* co krok, gdy płynie: pasażerowie jadą z nim */
void stk_berth(float *x, float *z, float *yaw);          /* miejsce przy molo */
void stk_world(float lx, float ly, float lz, float *x, float *y, float *z); /* punkt statku w świecie (y od lustra wody) */
int stk_lamps(RLamp *o, int max);
void stk_dry(void);
int stk_use(void);
const char *stk_prompt(void);
const char *stk_info(void);
int stk_debug(int n, char **t);
int stk_var(const char *n, int *v);
#define STK_D0 2.55f                   /* pokład główny, spacerowy i łodziowy nad wodą */
#define STK_D1 3.97f
#define STK_D2 5.39f
#endif
