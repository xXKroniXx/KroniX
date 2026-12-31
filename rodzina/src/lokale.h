/* Wnętrza domów nowego miasta: pokoje stoją naprawdę za drzwiami i oknami, bez zmiany mapy (lokale.c i lokale_*.c). */
#ifndef LOKALE_H
#define LOKALE_H
#include "miasto.h"
void lok_update(void);
void lok_reset(void);
void lok_sync(float x, float z);                                   /* po przeniesieniu gracza: okolica od razu */
int lok_ground(float x, float y, float z, float *g);
int lok_inside(float x, float y, float z);                         /* 1 = punkt jest w urządzonym domu */
int lok_room(float x, float y, float z, int *room);                /* numer piętra w pamięci (i pokoju) albo -1 */
int lok_resolve(float *x, float *z, float y, float r);
int lok_auto(V3 srodek, V3 p, V3 *n, float *gl);                   /* auto w hali: 1 = punkt p bryły o tym środku jest w środku albo w otwartej bramie; *gl > 0: ściana, mebel, człowiek */
int lok_hala(float x, float y, float z, float *g);                 /* podłoga hali pod autem: równa także nad kanałem naprawczym i pod podniesionym najazdem */
void lok_klakson(float x, float z);                                /* klakson przed zamkniętą bramą: w godzinach pracy ktoś otwiera */
int lok_ray(V3 a, V3 b, KxRayHit *h);
int lok_roof(float x, float y, float z);
int lok_hole(int k, float o[6]);                                   /* k-ty otwarty parter: środek, cos, sin, połówki; grunt się tam wycina */
int lok_door(void);                                                /* drzwi przed graczem: 0 nie ma, 1 otworzy, 2 zamknie, 3 zamknięte na klucz */
int lok_door_use(void);
int lok_any(void); int lok_os(float *yaw); /* kierunek ścian domu, w którym stoi gracz; 0 = nie jest w domu */
int lok_rzut(void);
void lok_strzal(void);                                             /* padł strzał: ludzie w środku reagują */
void lok_akcje_draw(void); void lok_akcje_update(void); void lok_akcje_hud(void);
int lok_use(void); const char *lok_prompt(void); int lok_klawisz_r(void); int lok_busy(void); int lok_siedzi(void); float lok_kes(void);
int lok_lozko(float *x, float *z, float *yaw, float *h);
int lok_people_push(float *x, float *z, float y, float r);
void lok_dom_new(void); void lok_dom_save(FILE *f); int lok_dom_load(const char *l); int lok_dom_flats(int i, float *x, float *z, const char **label);
int lok_prog(float *x, float *z, float *yaw);                      /* gracz w środku: próg domu (zapis gry); 0 = jest na dworze */
void lok_draw(void);
void lok_lights(void);
void lok_debug(const char *a, const char *b, const char *c);
float winda_oko(float *gy); /* kamera gracza jadącego windą */ int winda_zajeta(void); /* otwarty panel z piętrami */
#endif
