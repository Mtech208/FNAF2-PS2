/* fnaf2_core.cpp - transcripcion de frame_03.txt (volcado de eventos de FNaF 2).
 * Los numeros gNNN son los grupos del volcado. El orden de los bloques sigue el del
 * volcado porque en Fusion los eventos se evaluan de arriba abajo cada frame y un
 * grupo ve lo que cambiaron los anteriores en ese mismo frame. */
#include "fnaf2_core.h"
#include <string.h>

namespace f2 {

#define E_(a) (c->e[a])
#define AT(a, r) (c->e[a].pos == (r))

static const char* g_names[N_ANIM] = {
    "Toy Freddy", "Toy Bonnie", "Toy Chica", "Mangle", "Balloon Boy",
    "W. Freddy", "W. Bonnie", "W. Chica", "W. Foxy", "Puppet", "Golden Freddy", "Paper Pals"
};
const char* anim_name(int a) { return (a >= 0 && a < N_ANIM) ? g_names[a] : "?"; }

int ai_cap(int a)
{
    switch (a) {
        case OX: return 17;                 /* g650 */
        case GF: return 10;                 /* g651 */
        case NF: case NB: case NC: case NX: case BB: case OF: case OB: case OC:
            return 15;                      /* g677-684 */
        default: return 1000;
    }
}

int rnd(Core* c, int n)                     /* EXP_RANDOM n -> 0..n-1 */
{
    if (n <= 1) return 0;
    unsigned x = c->rng_s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    if (x == 0) x = 0x9E3779B9u;
    c->rng_s = x;
    return (int)((x >> 4) % (unsigned)n);
}

static int every(const Core* c, int ms)
{
    int p = ms * F2_FPS / 1000;
    if (p < 1) p = 1;
    return (c->frame % (unsigned)p) == 0;
}

/* ------------------------------------------------------------------ IA por noche/hora */
static void apply_night_start(Core* c)
{
    int i;
    if (c->night != 7) {                                    /* g516 */
        for (i = 0; i < N_ANIM; i++) c->ai[i] = 0;
    }
    /* g520/522/524/526: valores de inicio de noche */
    switch (c->night) {
        case 3: c->ai[OB] = 1; c->ai[BB] = 1; c->ai[OC] = 1; c->ai[OX] = 2;
                c->ai[GF] = (rnd(c, 1000) + 1) / 1000; break;
        case 4: c->ai[NX] = 5; c->ai[BB] = 3; c->ai[OX] = 7; c->ai[OB] = 1;
                c->ai[GF] = (rnd(c, 100) + 1) / 100; break;
        case 5: c->ai[NF] = 5; c->ai[OF] = 2; c->ai[OB] = 2; c->ai[OC] = 2; c->ai[NX] = 1;
                c->ai[BB] = 5; c->ai[OX] = 5; c->ai[GF] = (rnd(c, 100) + 1) / 100;
                c->ai[NB] = 2; c->ai[NC] = 2; break;
        case 6: c->ai[OF] = 5; c->ai[OB] = 5; c->ai[OC] = 5; c->ai[NX] = 3; c->ai[BB] = 5;
                c->ai[OX] = 10; c->ai[GF] = (rnd(c, 10) + 1) / 10; break;
        default: break;
    }
    if (c->night == 7) {                                    /* g621 */
        for (i = 0; i < N_ANIM; i++) if (i != SP && i != PP) c->ai[i] = c->custom_ai[i];
    }
    if (c->night < 6) c->ai[GF] = 0;                        /* g625: GF siempre 0 antes de la noche 6 */
    /* g636-642: Puppet */
    {
        static const int pup[8] = { 0, 1, 5, 8, 9, 10, 15, 15 };
        c->ai[SP] = pup[c->night < 1 ? 1 : (c->night > 7 ? 7 : c->night)];
    }
    c->ai[PP] = (rnd(c, 100) + 1) / 100;                    /* g643 */
}

static void apply_hour(Core* c)       /* g517-527: se ejecutan una vez al llegar la hora */
{
    int n = c->night, t = c->tod;
    if (n == 1 && t == 2) { c->ai[NB] = 2; c->ai[NC] = 2; }
    if (n == 1 && t == 3) { c->ai[NB] = 3; c->ai[NF] = 2; }
    if (n == 2 && t == 1) {
        c->ai[NF] = 2; c->ai[NB] = 3; c->ai[OX] = 1;
        c->ai[GF] = (rnd(c, 1000) + 1) / 1000;              /* g519: unica noche (<6) con GF posible */
        c->ai[BB] = 3; c->ai[NX] = 3; c->ai[NC] = 3;
    }
    if (n == 3 && t == 1) {
        c->ai[OF] = 2; c->ai[OC] = 2; c->ai[OX] = 3; c->ai[NB] = 1; c->ai[OB] = 3;
        c->ai[BB] = 2; c->ai[NC] = 1;
    }
    if (n == 4 && t == 2) { c->ai[OC] = 4; c->ai[OF] = 3; c->ai[OB] = 4; c->ai[NB] = 1; }
    if (n == 5 && t == 1) {
        c->ai[OF] = 5; c->ai[OB] = 5; c->ai[OC] = 5; c->ai[OX] = 7; c->ai[NX] = 10; c->ai[NF] = 1;
    }
    if (n == 6 && t == 2) {
        c->ai[OF] = 10; c->ai[OB] = 10; c->ai[OC] = 10; c->ai[NB] = 5; c->ai[NC] = 5;
        c->ai[BB] = 9; c->ai[NX] = 10; c->ai[NF] = 5; c->ai[GF] = 3; c->ai[OX] = 15;
    }
}

/* ------------------------------------------------------------------ init */
void init(Core* c, int night, const int* custom_ai, unsigned seed)
{
    int i;
    memset(c, 0, sizeof(*c));
    c->rng_s = seed ? seed : 0xC0FFEEu;
    c->night = night;
    c->tod = 12;                                            /* g485 */
    for (i = 0; i < N_ANIM; i++) c->custom_ai[i] = custom_ai ? custom_ai[i] : 0;

    /* g193: posiciones iniciales */
    E_(OB).pos = R_CAM8; E_(OC).pos = R_CAM8; E_(OF).pos = R_CAM8; E_(OX).pos = R_CAM8;
    E_(NB).pos = R_CAM9; E_(NC).pos = R_CAM9; E_(NF).pos = R_CAM9;
    E_(BB).pos = R_CAM10; E_(SP).pos = R_CAM11; E_(NX).pos = R_CAM12; E_(PP).pos = R_CAM4;
    c->your_view = (night != 7) ? R_CAM9 : R_CAM10;         /* g350-351 */

    apply_night_start(c);
    for (i = 0; i < N_ANIM; i++) if (c->ai[i] > ai_cap(i)) c->ai[i] = ai_cap(i);

    /* g687-691: bateria en frames de linterna */
    c->battery = (night <= 1) ? 7000 : (night == 2) ? 6000 : (night == 3) ? 5000 : (night == 4) ? 4000 : 3000;
    c->music = 2000;                                        /* g492 */
    c->flip_v1 = 1;                                         /* g745 */
    c->p_viewing0 = 1;
    c->random_image = rnd(c, 1000);
    /* g387-393 */
    c->time_allowed = (night <= 1) ? 100 : (night == 2) ? 80 : (night == 3) ? 60 : (night == 4) ? 55 : (night <= 6) ? 50 : 45;
    c->decide_path = 1;
}

/* ------------------------------------------------------------------ utilidades */
static void goto_room(Core* c, int a, int room) { E_(a).pos = room; }

static int anyone_at_hall_for_golden(const Core* c)  /* g613 */
{
    return !(AT(NC, R_HALL1) || AT(NF, R_HALL1) || AT(NX, R_HALL1) || AT(OB, R_HALL1) ||
             AT(OF, R_HALL2) || AT(NF, R_HALL2) || AT(OX, R_HALL1));
}

/* ------------------------------------------------------------------ step */
void step(Core* c, const Input* in)
{
    int i;
    if (c->finished || c->being_attacked > 0) {
        if (c->being_attacked > 0) c->attack_frames++;                 /* g449 */
        return;
    }
    c->frame++;
    c->blip = 0;

    /* ===================== g3-14 seleccion de camara ===================== */
    if (in->cam_select > 0 && c->viewing > 0) {
        c->viewing = in->cam_select;
        c->your_view = in->cam_select;
        c->blip = 1;
    }

    /* ===================== g34-42 'lit?' ===================== */
    {
        int key = in->light;
        int bb_gy = AT(BB, R_GOTYOU);
        if (key && c->battery > 0 && c->in_danger == 0 && !bb_gy && c->viewing == 0 && c->mask_v0 == 0) c->lit = 1;  /* g34 */
        if (key && c->battery > 0 && c->in_danger == 0 && !bb_gy && c->viewing > 0 && c->viewing != 10) c->lit = 1;  /* g35 */
        if (key && c->battery > 0 && c->in_danger == 0 && c->viewing == 10) c->lit = 1;                             /* g36 */
        if (c->battery <= 0) c->lit = 0;                                                                           /* g38 */
        if (c->in_danger == 1) c->lit = 0;                                                                         /* g39 */
        if (!key) c->lit = 0;                                                                                       /* g40 */
        if (c->mask_v0 == 2 && !c->p_lit_mask) c->lit = 0;                                                          /* g41 (NOTALWAYS) */
        c->p_lit_mask = (c->mask_v0 == 2);
        if (bb_gy) c->lit = 0;                                                                                      /* g42 */
    }

    /* ===================== g146-165 monitor y mascara ===================== */
    if (in->monitor && c->flip_v0 == 0 && c->flip_v1 == 0 && c->mask_v0 == 0 &&
        c->in_danger == 0 && c->being_attacked == 0) {                                   /* g146 */
        c->flip_up_anim = F2_UNKNOWN_FLIP_UP;
        c->flip_v0 = 1; c->flip_v1 = 1;
    }
    if (c->flip_v0 == 2 && c->drop_everything == 1) {                                    /* g147 */
        c->flip_v0 = 3; c->flip_down_anim = F2_UNKNOWN_FLIP_DOWN; c->flip_v1 = 1;
        c->flip_down_v2 = 0;
        c->viewing = 0;
    }
    if (c->flip_up_anim > 0 && --c->flip_up_anim == 0) {                                 /* g148-150 */
        if (c->last_viewed == 0) {
            if (c->night < 7) { c->viewing = 9; c->your_view = R_CAM9; }
            else              { c->viewing = 7; c->your_view = R_CAM7; }
        } else c->viewing = c->last_viewed;
        c->flip_v0 = 2; c->blip = 1;
    }
    if (c->flip_down_anim > 0 && --c->flip_down_anim == 0) {                             /* g151-152 */
        if (c->being_attacked == 0) c->flip_v0 = 0;
    }
    if (!in->monitor && !in->mask) c->flip_v1 = 0;                                        /* g153 'button reset' */
    if (c->viewing > 0 && every(c, 200)) c->last_viewed = c->viewing;                    /* g154 */
    if (in->mask && c->mask_v0 == 0 && c->flip_v1 == 0 && c->viewing == 0 &&
        c->being_attacked == 0) {                                                        /* g161 */
        c->flip_v1 = 1; c->mask_v0 = 1; c->mask_anim = F2_UNKNOWN_MASK_DOWN;
    }
    if (c->mask_v0 == 2 && c->drop_everything == 1) {                                    /* g162 */
        c->flip_v1 = 1; c->mask_v0 = 3; c->mask_anim = F2_UNKNOWN_MASK_UP;
    }
    if (c->mask_anim > 0 && --c->mask_anim == 0) {                                       /* g163-165 */
        if (c->mask_v0 == 1) c->mask_v0 = 2;
        else if (c->mask_v0 == 3 && c->being_attacked == 0) c->mask_v0 = 0;
    }

    /* ===================== g169 bateria ===================== */
    if (c->lit == 1 && c->battery > 0) c->battery--;

    /* ===================== g175-176 Balloon Boy + monitor ===================== */
    if (AT(BB, R_OFFICE) && c->flip_up_anim > 0) E_(BB).v6 = 1;                          /* g175 */
    if (E_(BB).v6 == 1 && c->flip_up_anim == 0) { goto_room(c, BB, R_GOTYOU); E_(BB).v6 = 2; }  /* g176 */
    /* g177/179: con la mascara puesta se va (1/10 por s o a los 5 s de mascara) */
    if (AT(BB, R_OFFICE) && c->mask_v0 == 2 && every(c, 1000) && rnd(c, 10) == 1) goto_room(c, BB, R_CAM10);
    if (c->mask_v0 == 2 && !c->p_mask2) { E_(BB).v12 = 0; E_(NX).v12 = 0; E_(NC).v12 = 0; }  /* g178 */
    if (AT(BB, R_OFFICE) && c->mask_v0 == 2 && E_(BB).v12 >= 5) { goto_room(c, BB, R_CAM10); E_(BB).v12 = 0; }
    c->p_mask2 = (c->mask_v0 == 2);

    /* ===================== g185-189 luces de ductos ===================== */
    if (every(c, 200)) { c->left_light = 0; c->right_light = 0; }                       /* g185 */
    if (in->vent_left && c->viewing == 0 && !AT(BB, R_GOTYOU) && c->mask_v0 == 0) c->left_light = 1;   /* g186 */
    if (in->vent_right && c->viewing == 0 && c->mask_v0 == 0 && !AT(BB, R_GOTYOU)) c->right_light = 1; /* g188 */

    /* ===================== g197-207 tiradas de activacion cada 5 s ===================== */
    if (every(c, 5000)) {
        if (rnd(c, 20) + 1 <= c->ai[OF]) E_(OF).v0 = 1;                                  /* g197 */
        if (rnd(c, 20) + 1 <= c->ai[OB]) E_(OB).v0 = 1;                                  /* g198 */
        if (rnd(c, 20) + 1 <= c->ai[OC]) E_(OC).v0 = 1;                                  /* g199 */
        if (rnd(c, 20) < c->ai[GF] && c->viewing > 0 && !c->yellowbear && c->flip_up_anim == 0) {
            c->yellowbear = 1; c->yellowbear_v0 = 0;                                      /* g200 */
        }
        if ((21 + rnd(c, 5)) - E_(OX).v3 <= c->ai[OX]) { E_(OX).v0 = 1; E_(OX).v3 = 0; } /* g201 */
        if (rnd(c, 20) + 1 <= c->ai[NF]) E_(NF).v0 = 1;                                  /* g202 */
        if (rnd(c, 20) + 1 <= c->ai[NB]) E_(NB).v0 = 1;                                  /* g203 */
        if (rnd(c, 20) + 1 <= c->ai[NC]) E_(NC).v0 = 1;                                  /* g204 */
        if (rnd(c, 20) < c->ai[NX]) E_(NX).v0 = 1;                                       /* g205 */
        if (rnd(c, 20) < c->ai[BB]) E_(BB).v0 = 1;                                       /* g206 */
        if (rnd(c, 20) + 1 <= c->ai[PP]) E_(PP).v0 = 1;                                  /* g207 */
    }

    /* ===================== g208-224 activado -> 'moviendose' ===================== */
    {
        const int n7 = (c->night == 7);
        #define PROMOTE(a) { E_(a).v0 = 2; E_(a).v2 = 10; }
        #define READY(a) (E_(a).v0 == 1 && E_(a).v1 == 0)
        if (READY(OF) && E_(OF).pos != c->your_view && !AT(OC, R_CAM8) && !AT(OB, R_CAM8) && !n7) PROMOTE(OF)  /* g208 */
        if (READY(OF) && E_(OF).pos != c->your_view && n7) PROMOTE(OF)                                          /* g209 */
        if (READY(OB) && E_(OB).pos != c->your_view) PROMOTE(OB)                                                /* g210 */
        if (READY(OC) && E_(OC).pos != c->your_view && !AT(OB, R_CAM8) && !n7) PROMOTE(OC)                      /* g211 */
        if (READY(OC) && E_(OC).pos != c->your_view && n7) PROMOTE(OC)                                          /* g212 */
        if (READY(OX)) PROMOTE(OX)                                                                              /* g213 */
        if (READY(NF) && !AT(NC, R_CAM9) && !n7) PROMOTE(NF)                                                    /* g214 */
        if (READY(NF) && n7) PROMOTE(NF)                                                                        /* g215 */
        if (READY(NF) && AT(NC, R_CAM9) && !n7) E_(NF).v0 = 0;                                                  /* g216 */
        if (READY(NB)) PROMOTE(NB)                                                                              /* g217 */
        if (READY(NC) && !AT(NB, R_CAM9) && !n7) PROMOTE(NC)                                                    /* g218 */
        if (READY(NC) && n7) PROMOTE(NC)                                                                        /* g219 */
        if (READY(NC) && AT(NB, R_CAM9) && !n7) E_(NC).v0 = 0;                                                  /* g220 */
        if (READY(NX) && c->viewing > 0 && E_(NX).pos != c->your_view) PROMOTE(NX)                              /* g221 */
        if (READY(NX) && c->viewing == 0 && c->hall_light == 0) PROMOTE(NX)                                     /* g222 */
        if (READY(BB)) PROMOTE(BB)                                                                              /* g223 */
        if (READY(PP) && E_(PP).pos != c->your_view) PROMOTE(PP)                                                /* g224 */
        #undef PROMOTE
        #undef READY
    }

    /* g225-237: enfriamientos (v1) bajan 1 por frame */
    for (i = 0; i < N_ANIM; i++) {
        if (i == GF) continue;
        if (E_(i).v1 > 0) E_(i).v1--;
    }
    /* g230/232/283: rafaga de estatica cuando un Toy 'moviendose' esta en la camara que miras */
    if (c->viewing > 0) {
        if (E_(NB).pos == c->your_view && E_(NB).v0 == 2) c->static_frames = 50 + rnd(c, 100);
        if (E_(NC).pos == c->your_view && E_(NC).v0 == 2) c->static_frames = 50 + rnd(c, 100);
        if (E_(NF).pos == c->your_view && E_(NF).v0 == 2) c->static_frames = 50 + rnd(c, 100);
    }

    /* ===================== g238-243 Old Freddy ===================== */
    if (E_(OF).v0 == 2) {
        if (AT(OF, R_CAM8)) { E_(OF).v0 = 0; goto_room(c, OF, R_CAM7); }                                       /* g238 */
        else if (AT(OF, R_CAM7)) { E_(OF).v0 = 0; goto_room(c, OF, R_CAM3); }                                  /* g239 */
        else if (AT(OF, R_CAM3) && c->hall_light == 0 && c->decide_path == 1) { E_(OF).v0 = 0; goto_room(c, OF, R_HALL2); } /* g240 */
        else if (AT(OF, R_CAM3) && c->hall_light == 0 && c->decide_path == 2) { E_(OF).v0 = 0; goto_room(c, OF, R_CAM7); } /* g241 */
        else if (AT(OF, R_HALL2) && c->mask_v0 == 2 && c->hall_light == 0) {                                  /* g242 */
            E_(OF).v0 = 0; goto_room(c, OF, R_CAM3); E_(OF).v1 = 5000 - c->night * 500;
        } else if (AT(OF, R_HALL2) && c->viewing > 0 && c->office_occupied == 0) {                             /* g243 */
            E_(OF).v0 = 0; goto_room(c, OF, R_OFFICE); c->office_occupied = 1;
        }
    }
    /* ===================== g244-248 Old Bonnie ===================== */
    if (E_(OB).v0 == 2) {
        if (AT(OB, R_CAM8)) { E_(OB).v0 = 0; goto_room(c, OB, R_CAM7); E_(OF).v0 = 0; E_(OC).v0 = 0; }        /* g244 */
        else if (AT(OB, R_CAM7) && c->hall_light == 0) { E_(OB).v0 = 0; goto_room(c, OB, R_HALL1); }           /* g245 */
        else if (AT(OB, R_HALL1) && c->hall_light == 0) { E_(OB).v0 = 0; goto_room(c, OB, R_CAM1); }           /* g246 */
        else if (AT(OB, R_CAM1)) { E_(OB).v0 = 0; goto_room(c, OB, R_CAM5); }                                  /* g247 */
        else if (AT(OB, R_CAM5) && c->viewing > 0 && c->in_danger == 0 && c->office_occupied == 0) {           /* g248 */
            E_(OB).v0 = 0; goto_room(c, OB, R_OFFICE); c->office_occupied = 1;
        }
    }
    /* ===================== g249-252 Old Chica ===================== */
    if (E_(OC).v0 == 2) {
        if (AT(OC, R_CAM8)) { E_(OC).v0 = 0; goto_room(c, OC, R_CAM4); E_(OF).v0 = 0; }                        /* g249 */
        else if (AT(OC, R_CAM4)) { E_(OC).v0 = 0; goto_room(c, OC, R_CAM2); }                                  /* g250 */
        else if (AT(OC, R_CAM2)) { E_(OC).v0 = 0; goto_room(c, OC, R_CAM6); }                                  /* g251 */
        else if (AT(OC, R_CAM6) && c->viewing > 0 && c->in_danger == 0 && c->office_occupied == 0) {           /* g252 */
            E_(OC).v0 = 0; goto_room(c, OC, R_OFFICE); c->office_occupied = 1;
        }
    }
    /* ===================== g253-254 Old Foxy ===================== */
    if (E_(OX).v0 == 2) {
        if (AT(OX, R_CAM8) && c->hall_light == 0) {                                                            /* g253 */
            E_(OX).v0 = 0; goto_room(c, OX, R_HALL1); E_(OX).v2 = 10; E_(OX).v3 = 0;
        } else if (AT(OX, R_HALL1) && c->hall_light == 0) {                                                    /* g254 */
            E_(OX).v0 = 0; goto_room(c, OX, R_GOTYOU);
        }
    }
    /* ===================== g255-267 Mangle (new foxy) ===================== */
    if (E_(NX).v0 == 2) {
        if (AT(NX, R_CAM12)) { E_(NX).v0 = 0; goto_room(c, NX, R_CAM11); }                                     /* g255 */
        else if (AT(NX, R_CAM11)) { E_(NX).v0 = 0; goto_room(c, NX, R_CAM10); }                                /* g256 */
        else if (AT(NX, R_CAM10)) { E_(NX).v0 = 0; goto_room(c, NX, R_CAM7); }                                 /* g257 */
        else if (AT(NX, R_CAM7) && c->hall_light == 0) { E_(NX).v0 = 0; goto_room(c, NX, R_HALL1); }           /* g258 */
        else if (AT(NX, R_HALL1) && c->hall_light == 0) { E_(NX).v0 = 0; goto_room(c, NX, R_CAM2); }           /* g259 */
        else if (AT(NX, R_CAM2) && c->decide_path == 1) { E_(NX).v0 = 0; goto_room(c, NX, R_CAM6); }           /* g260 */
        else if (AT(NX, R_CAM2) && c->decide_path == 2) { E_(NX).v0 = 0; goto_room(c, NX, R_CAM1); }           /* g261 */
        else if (AT(NX, R_CAM6) && c->viewing > 0 && c->flip_up_anim == 0) { E_(NX).v0 = 0; goto_room(c, NX, R_OFFICE); } /* g262 */
        else if (AT(NX, R_CAM1) && c->hall_light == 0) { E_(NX).v0 = 0; goto_room(c, NX, R_CAM2); }            /* g263 */
    }
    if (AT(NX, R_OFFICE) && c->mask_v0 == 2 && every(c, 1000) && rnd(c, 10) == 1) {                            /* g264 */
        E_(NX).v0 = 0; goto_room(c, NX, R_CAM7);
    }
    if (AT(NX, R_OFFICE) && c->mask_v0 == 2 && E_(NX).v12 >= 5) {                                              /* g265 */
        E_(NX).v0 = 0; goto_room(c, NX, R_CAM7); E_(NX).v12 = 0;
    }
    if (AT(NX, R_OFFICE) && c->flip_up_anim > 0) E_(NX).v7 = 1;                                                /* g266 */
    if (E_(NX).v7 == 1 && c->flip_up_anim == 0) { E_(NX).v0 = 0; goto_room(c, NX, R_GOTYOU); E_(NX).v7 = 2; } /* g267 */
    /* ===================== g268-275 Puppet (sockpuppet) ===================== */
    if (E_(SP).v0 == 2) {
        if (AT(SP, R_CAM11)) { E_(SP).v0 = 0; goto_room(c, SP, R_CAM10); }                                     /* g268 */
        else if (AT(SP, R_CAM10)) { E_(SP).v0 = 0; goto_room(c, SP, R_CAM7); }                                 /* g269 */
        else if (AT(SP, R_CAM7) && E_(SP).v2 == 1) { E_(SP).v0 = 0; goto_room(c, SP, R_CAM3); }                /* g270 */
        else if (AT(SP, R_CAM7) && E_(SP).v2 == 2) { E_(SP).v0 = 0; goto_room(c, SP, R_CAM4); }                /* g271 */
        else if (AT(SP, R_CAM3)) { E_(SP).v0 = 0; goto_room(c, SP, R_CAM1); }                                  /* g272 */
        else if (AT(SP, R_CAM1)) { E_(SP).v0 = 0; goto_room(c, SP, R_OFFICE); }                                /* g273 */
        else if (AT(SP, R_CAM4)) { E_(SP).v0 = 0; goto_room(c, SP, R_CAM2); }                                  /* g274 */
        else if (AT(SP, R_CAM2)) { E_(SP).v0 = 0; goto_room(c, SP, R_OFFICE); }                                /* g275 */
    }
    /* g276 Paper Pals */
    if (E_(PP).v0 == 2 && AT(PP, R_CAM4) && c->viewing > 0 && c->your_view != R_CAM4) {
        E_(PP).v0 = 0; goto_room(c, PP, R_OFFICE);
    }
    /* ===================== g277-282 Balloon Boy ===================== */
    if (E_(BB).v0 == 2) {
        if (AT(BB, R_CAM10)) { E_(BB).v0 = 0; goto_room(c, BB, R_CAM7); }                                      /* g277 */
        else if (AT(BB, R_CAM7)) { E_(BB).v0 = 0; goto_room(c, BB, R_CAM3); }                                  /* g278 */
        else if (AT(BB, R_CAM3)) { E_(BB).v0 = 0; goto_room(c, BB, R_CAM1); }                                  /* g279 */
        else if (AT(BB, R_CAM1)) { E_(BB).v0 = 0; goto_room(c, BB, R_CAM5); }                                  /* g280 */
        else if (AT(BB, R_CAM5) && c->viewing > 0 && c->flip_up_anim == 0) { E_(BB).v0 = 0; goto_room(c, BB, R_OFFICE); } /* g281 */
        else if (AT(BB, R_CAM2)) { E_(BB).v0 = 0; goto_room(c, BB, R_CAM1); }                                  /* g282 */
    }
    /* ===================== g284-287 Toy Freddy ===================== */
    if (E_(NF).v0 == 2) {
        if (AT(NF, R_CAM9)) { E_(NF).v0 = 0; goto_room(c, NF, R_CAM10); }                                      /* g284 */
        else if (AT(NF, R_CAM10) && c->hall_light == 0) { E_(NF).v0 = 0; goto_room(c, NF, R_HALL1); }          /* g285 */
        else if (AT(NF, R_HALL1) && c->hall_light == 0) { E_(NF).v0 = 0; goto_room(c, NF, R_HALL2); }          /* g286 */
        else if (AT(NF, R_HALL2) && c->viewing > 0 && c->office_occupied == 0) {                               /* g287 */
            E_(NF).v0 = 0; goto_room(c, NF, R_OFFICE); c->office_occupied = 1;
        }
    }
    /* ===================== g288-292 Toy Bonnie ===================== */
    if (E_(NB).v0 == 2) {
        if (AT(NB, R_CAM9)) { E_(NB).v0 = 0; goto_room(c, NB, R_CAM3); }                                       /* g288 */
        else if (AT(NB, R_CAM3)) { E_(NB).v0 = 0; goto_room(c, NB, R_CAM4); }                                  /* g289 */
        else if (AT(NB, R_CAM4)) { E_(NB).v0 = 0; goto_room(c, NB, R_CAM2); }                                  /* g290 */
        else if (AT(NB, R_CAM2)) { E_(NB).v0 = 0; goto_room(c, NB, R_CAM6); E_(NB).v1 = 500; }                 /* g291 */
        else if (AT(NB, R_CAM6) && c->right_light == 0 && c->viewing == 0) {                                   /* g292 */
            E_(NB).v0 = 0; goto_room(c, NB, R_OFFICE); E_(NB).v1 = 1000 - c->night * 100;
        }
    }
    /* ===================== g293-299 Toy Chica ===================== */
    if (E_(NC).v0 == 2) {
        if (AT(NC, R_CAM9) && !AT(NB, R_CAM9) && c->night != 7) { E_(NC).v0 = 0; goto_room(c, NC, R_CAM7); }   /* g293 */
        else if (AT(NC, R_CAM9) && c->night == 7) { E_(NC).v0 = 0; goto_room(c, NC, R_CAM7); }                 /* g294 */
        else if (AT(NC, R_CAM7) && c->hall_light == 0) { E_(NC).v0 = 0; goto_room(c, NC, R_HALL1); }           /* g295 */
        else if (AT(NC, R_HALL1) && c->hall_light == 0) { E_(NC).v0 = 0; goto_room(c, NC, R_CAM1); }           /* g296 */
        else if (AT(NC, R_CAM1)) { E_(NC).v0 = 0; goto_room(c, NC, R_CAM5); }                                  /* g297 */
        else if (AT(NC, R_CAM4) && c->hall_light == 0) { E_(NC).v0 = 0; goto_room(c, NC, R_HALL1); }           /* g298 */
        else if (AT(NC, R_CAM5)) { E_(NC).v0 = 0; goto_room(c, NC, R_OFFICE); }                                /* g299 */
    }

    /* ===================== g300-308 Toy Bonnie frente a la mascara ===================== */
    if (AT(NB, R_OFFICE) && c->mask_v0 == 2 && c->in_danger == 0 && c->blackout_v0 == 0 &&
        c->slide_anim == 0 && every(c, 500) && rnd(c, 2) == 1) c->slide_anim = F2_UNKNOWN_TB_SLIDE;            /* g300 */
    if (AT(NB, R_OFFICE) && c->mask_v0 == 2 && c->in_danger == 1 && c->slide_anim == 0 &&
        every(c, 1000) && rnd(c, 3) == 1) { E_(NB).v0 = 0; goto_room(c, NB, R_CAM3); }                         /* g301 */
    if (c->slide_anim > 0 && --c->slide_anim == 0) {                                                           /* g305 */
        E_(NB).v0 = 0;
        if (c->got_you_stage == 2) goto_room(c, NB, R_GOTYOU);
        else goto_room(c, NB, R_CAM3);
        c->in_danger = 0; c->blackout_v0 = 0; c->bl_v1 = 0; c->blackout_v2 = 0; c->got_you_stage = 0;
    }
    if (c->slide_anim > 0) c->in_danger = 1;                                                                   /* g307 */
    /* g309-311 'in danger' al bajar el monitor con un Withered en la oficina */
    if (AT(OB, R_OFFICE) && c->viewing == 0 && c->in_danger == 0) c->in_danger = 1;
    if (AT(OC, R_OFFICE) && c->viewing == 0 && c->in_danger == 0) c->in_danger = 1;
    if (AT(OF, R_OFFICE) && c->viewing == 0 && c->in_danger == 0) c->in_danger = 1;

    /* ===================== g314-321 la linterna en camara 'aturde' ===================== */
    if (c->viewing > 0 && c->lit == 1) {
        if (E_(OF).pos == c->your_view && c->viewing != 8) E_(OF).v1 = F2_UNKNOWN_STUN_TIME;
        if (E_(OB).pos == c->your_view && c->viewing != 8) E_(OB).v1 = F2_UNKNOWN_STUN_TIME;
        if (E_(OC).pos == c->your_view && c->viewing != 8) E_(OC).v1 = F2_UNKNOWN_STUN_TIME;
        if (E_(NF).pos == c->your_view && c->viewing != 9) E_(NF).v1 = F2_UNKNOWN_STUN_TIME;
        if (E_(NB).pos == c->your_view && c->viewing != 9) E_(NB).v1 = F2_UNKNOWN_STUN_TIME;
        if (E_(NC).pos == c->your_view && c->viewing != 9) E_(NC).v1 = F2_UNKNOWN_STUN_TIME;
        if (E_(NX).pos == c->your_view && c->viewing != 11) E_(NX).v1 = F2_UNKNOWN_STUN_TIME;
        if (E_(PP).pos == c->your_view) {
            int s = F2_UNKNOWN_STUN_TIME - c->night * 50;
            E_(PP).v1 = s > 0 ? s : 0;
        }
    }
    /* g322-331: v2 ('acaba de moverse') baja 1 por frame */
    for (i = 0; i < N_ANIM; i++) if (i != SP && i != GF && E_(i).v2 > 0) E_(i).v2--;
    /* g332-341: rafaga de estatica al moverse algo dentro de la camara que miras */
    c->footsteps = 0;
    for (i = 0; i < N_ANIM; i++) {
        if (i == SP || i == GF) continue;
        if (E_(i).v2 > 0) c->footsteps = 1;
        if (c->viewing > 0 && E_(i).v2 > 0 && E_(i).pos == c->your_view) c->static_frames = 20 + rnd(c, 100);
    }
    if (c->static_frames > 0 && c->frame > 1) c->static_frames--;                                              /* g346 */

    /* ===================== g352-356 luz del pasillo / Toy Freddy bajo la mesa ===================== */
    if (every(c, 1000)) c->hall_light = 0;                                                                     /* g352 */
    if (c->viewing == 0 && c->battery > 0 && c->lit == 1) c->hall_light = 1;                                   /* g353 */
    {
        int cond = (c->viewing == 0 && c->in_danger == 0 && AT(NF, R_OFFICE));
        if (cond && !c->p_nf_under) { c->under_table = 1; c->in_danger = 1; }                                  /* g354 */
        c->p_nf_under = cond;
        if (c->viewing > 0) c->under_table = 0;                                                                /* g355 */
        if (!AT(NF, R_OFFICE)) c->under_table = 0;                                                             /* g356 */
    }

    /* ===================== g357-367 Puppet: sale de la caja ===================== */
    {
        int ai_sp = c->ai[SP];
        if (ai_sp > 0 && c->music <= 0 && every(c, 1000) && E_(SP).v18 < 3 && rnd(c, 20) <= ai_sp &&
            c->lit == 0 && c->viewing == 11) { E_(SP).v3 = 0; E_(SP).v18++; }                                  /* g358 */
        if (ai_sp > 0 && c->music <= 0 && every(c, 1000) && E_(SP).v18 < 3 && rnd(c, 20) <= ai_sp &&
            c->viewing != 11) { E_(SP).v3 = 0; E_(SP).v18++; }                                                 /* g359 */
        if (ai_sp > 0 && every(c, 1000) && rnd(c, 20) <= ai_sp && E_(SP).v18 >= 3 && E_(SP).v1 == 0 &&
            E_(SP).pos != R_OFFICE && E_(SP).pos != R_GOTYOU) {                                                /* g360: una vez v18>=3 no lo frena la caja */
            E_(SP).v3 = 0; E_(SP).v0 = 2;
        }
        if (every(c, 1000)) E_(SP).v2 = rnd(c, 2) + 1;                                                         /* g361 */
    }

    /* ===================== g378-401 'in danger': apagon, tiempo para la mascara ===================== */
    if (c->in_danger == 1) c->blackout_v0++;                                                                   /* g378 */
    if (c->blackout_v0 < 0) c->blackout_v0 = 0;
    if (c->blackout_v0 > 20 && c->blackout_v0 < 100) c->bl_v1 = rnd(c, 50);                                    /* g381 */
    if (c->blackout_v0 >= 100 && c->blackout_v0 < 200) c->bl_v1 = rnd(c, 50) + 20;                             /* g382 */
    if (c->blackout_v0 >= 200) c->bl_v1 = 100;                                                                 /* g383 */
    c->blackout_visible = (c->bl_v1 >= 25);                                                                    /* g384-385 */
    {
        if (c->in_danger == 1 && !c->p_in_danger) { c->blackout_v2 = 1; }                                      /* g398 */
        if (c->in_danger > 0 && !c->p_in_danger) {                                                             /* g394 */
            c->time_left = c->time_allowed; c->got_you_stage = 1;
        }
        c->p_in_danger = (c->in_danger > 0);
        if (c->time_left > 0) c->time_left--;                                                                  /* g395 */
        if (c->time_left <= 0 && c->got_you_stage == 1) c->got_you_stage = 2;                                  /* g396 */
        if (c->got_you_stage == 1 && c->mask_v0 == 2) c->got_you_stage = 0;                                    /* g397 */
        if (c->blackout_v0 >= 300) c->blackout_v2++;                                                           /* g399 */
        if (c->blackout_v2 >= 250) { c->bl_v1 = 0; c->blackout_v2 = 0; c->blackout_v0 = 0; }                   /* g400 */
        {
            int e300 = (c->blackout_v0 >= 300);
            if (e300 && !c->p_blackout300) c->check_and_move = 1;                                              /* g401 */
            c->p_blackout300 = e300;
        }
        if (c->viewing > 0 && c->blackout_v2 > 0 && !c->p_viewing_up) c->blackout_v2 = 250;                    /* g666 (flanco) */
    }

    /* ===================== g402-419 'check and move': se van o te cazan ===================== */
    if (c->check_and_move == 1) {
        #define LEAVE(a, room) { c->check_and_move = 0; c->in_danger = 0; goto_room(c, a, room); E_(a).v0 = 0; \
                                 E_(a).v1 = rnd(c, 500) / c->night; }
        if (AT(OF, R_OFFICE) && c->got_you_stage == 0) LEAVE(OF, R_CAM8)                                       /* g402 */
        if (c->check_and_move == 1 && AT(OB, R_OFFICE) && c->got_you_stage == 0) LEAVE(OB, R_CAM7)             /* g403 */
        if (c->check_and_move == 1 && AT(OC, R_OFFICE) && c->got_you_stage == 0) LEAVE(OC, R_CAM4)             /* g404 */
        if (c->check_and_move == 1 && AT(OF, R_OFFICE) && c->got_you_stage == 2) LEAVE(OF, R_GOTYOU)           /* g405 */
        if (c->check_and_move == 1 && AT(OB, R_OFFICE) && c->got_you_stage == 2) LEAVE(OB, R_GOTYOU)           /* g411 */
        if (c->check_and_move == 1 && AT(OC, R_OFFICE) && c->got_you_stage == 2) LEAVE(OC, R_GOTYOU)           /* g412 */
        if (c->check_and_move == 1 && c->slide_anim > 0 && c->got_you_stage == 2) { LEAVE(NB, R_GOTYOU) c->slide_anim = 0; } /* g413 */
        if (c->check_and_move == 1 && AT(NF, R_OFFICE) && c->got_you_stage == 0) { LEAVE(NF, R_CAM9) c->under_table = 0; }  /* g415 */
        if (c->check_and_move == 1 && AT(NF, R_OFFICE) && c->got_you_stage == 2) { LEAVE(NF, R_GOTYOU) c->under_table = 0; } /* g416 */
        if (c->check_and_move == 1 && c->slide_anim > 0 && c->got_you_stage == 0) { LEAVE(NB, R_CAM3) c->slide_anim = 0; }  /* g417 */
        if (c->check_and_move == 1 && AT(NC, R_OFFICE) && c->got_you_stage == 0) LEAVE(NC, R_CAM7)             /* g419 */
        #undef LEAVE
    }
    /* g406-408: demasiado tiempo con el monitor arriba y un Withered en la oficina */
    {
        int lim = 20 - c->night * 2;
        if (AT(OF, R_OFFICE) && c->viewing > 0 && E_(OF).v25 >= lim) { goto_room(c, OF, R_GOTYOU); E_(OF).v0 = 0; E_(OF).v1 = rnd(c, 500) / c->night; }
        if (AT(OB, R_OFFICE) && c->viewing > 0 && E_(OF).v25 >= lim) { goto_room(c, OB, R_GOTYOU); E_(OB).v0 = 0; E_(OB).v1 = rnd(c, 500) / c->night; }
        if (AT(OC, R_OFFICE) && c->viewing > 0 && E_(OF).v25 >= lim) { goto_room(c, OC, R_GOTYOU); E_(OC).v0 = 0; E_(OC).v1 = rnd(c, 500) / c->night; }
    }
    if (AT(NB, R_OFFICE) && c->viewing > 0 && E_(NB).v1 == 0) { goto_room(c, NB, R_GOTYOU); E_(NB).v0 = 0; }    /* g410 */

    /* ===================== g420-434 ataques desde 'got you box' ===================== */
    {
        int fd = (c->flip_down_anim > 0);
        int mu = (c->mask_v0 == 3);
        int tick = every(c, 1000);
        #define TRY(cond, id) if (c->being_attacked == 0 && (cond)) c->being_attacked = (id);
        TRY(AT(OF, R_GOTYOU) && fd, ATK_OF)                                                                     /* g420 */
        TRY(AT(OF, R_GOTYOU) && mu, ATK_OF)                                                                     /* g421 */
        TRY(AT(OF, R_GOTYOU) && c->mask_v0 == 2 && tick && rnd(c, 2) == 1, ATK_OF)                              /* g422 */
        TRY(AT(OB, R_GOTYOU) && c->mask_v0 == 2 && tick && rnd(c, 2) == 1, ATK_OB)                              /* g423 */
        TRY(AT(OC, R_GOTYOU) && c->mask_v0 == 2 && tick && rnd(c, 2) == 1, ATK_OC)                              /* g424 */
        TRY(AT(NF, R_GOTYOU) && c->mask_v0 == 2 && tick && rnd(c, 2) == 1, ATK_NF)                              /* g425 */
        TRY(AT(OB, R_GOTYOU) && fd, ATK_OB)                                                                     /* g426 */
        TRY(AT(OB, R_GOTYOU) && mu, ATK_OB)                                                                     /* g427 */
        TRY(AT(OC, R_GOTYOU) && fd, ATK_OC)                                                                     /* g428 */
        TRY(AT(OC, R_GOTYOU) && mu, ATK_OC)                                                                     /* g429 */
        TRY(AT(NB, R_GOTYOU) && fd, ATK_NB)                                                                     /* g430 */
        TRY(AT(NC, R_GOTYOU) && fd, ATK_NC)                                                                     /* g431 */
        TRY(AT(NF, R_GOTYOU) && fd, ATK_NF)                                                                     /* g432 */
        TRY(AT(NF, R_GOTYOU) && mu, ATK_NF)                                                                     /* g433 */
        TRY(c->gold_v0 > 100 && tick, ATK_GF)                                                                   /* g434 (+g614: 'golden' en got you box) */
        /* g435-437 Foxy */
        TRY(AT(OX, R_GOTYOU) && every(c, 10000) && c->viewing == 0 && c->in_danger == 0, ATK_OX)               /* g435 */
        TRY(AT(OX, R_GOTYOU) && every(c, 10000) && c->viewing > 0 && c->in_danger == 0, ATK_OX)                /* g436 */
        TRY(AT(OX, R_GOTYOU) && c->viewing == 0 && c->hall_light == 1 && c->in_danger == 0, ATK_OX)            /* g437 */
        /* g438 Puppet */
        TRY(AT(SP, R_GOTYOU), ATK_SP)
        #undef TRY
    }
    if (c->being_attacked > 0) { c->drop_everything = 1; c->attack_frames = 1; }                               /* g479 */

    /* ===================== g475-479 'drop everything' ===================== */
    if (c->drop_everything == 1 && c->being_attacked == 0) c->drop_everything = 0;                              /* g475 */
    if (in->monitor && c->flip_v0 == 2 && c->flip_v1 == 0 && c->mask_v0 == 0) c->drop_everything = 1;          /* g476 */
    if (in->mask && c->mask_v0 == 2 && c->flip_v1 == 0 && c->viewing == 0 && c->in_danger == 0) c->drop_everything = 1; /* g477 */
    if (AT(SP, R_OFFICE) && every(c, 1000) && rnd(c, 10) == 1) goto_room(c, SP, R_GOTYOU);                      /* g478 */

    /* ===================== g482-485 reloj ===================== */
    if (every(c, 1000)) c->am_sec++;                                                                            /* g482 */
    if (c->am_sec >= 70 && c->tod == 12) { c->am_sec = 0; c->tod = 1; apply_hour(c); }                          /* g483 */
    else if (c->am_sec >= 70 && c->tod != 12) { c->am_sec = 0; c->tod++; apply_hour(c); }                       /* g484 */
    if (c->tod == 6) { c->finished = 1; return; }                                                               /* g514 */

    /* ===================== g490-505 caja de musica ===================== */
    /* g491: se puede seguir dando cuerda en CAM 11 aunque v18 >= 3, pero g360 ya no la detiene */
    int can_wind = (in->wind && c->viewing == 11);
    if (can_wind) { c->music += 5; c->music_v1 = 10; }                                                          /* g491 */
    if (c->music_v1 == 0 && c->music > 0 && every(c, 50)) {
        int d = 0;
        if (c->night == 1 && c->tod != 12 && c->tod != 1) d = 2;                                                /* g493 */
        else if (c->night == 2) d = 2;                                                                          /* g494 */
        else if (c->night == 3) d = 3;                                                                          /* g495 */
        else if (c->night == 4) d = 4;                                                                          /* g497 */
        else if (c->night == 5) d = 5;                                                                          /* g498 */
        else if (c->night == 6 || c->night == 7) d = 6;                                                         /* g499-500 */
        c->music -= d;
    }
    if (c->music_v1 > 0) c->music_v1--;                                                                         /* g501 */
    if (can_wind && c->music < 300) c->music = 300;                                                              /* g505 */
    if (c->night == 1 && (c->tod == 12 || c->tod == 1)) c->music = 2000;                                        /* g605-606 */
    if (c->music > 2000) c->music = 2000;                                                                       /* g555 */
    if (c->music < 0) c->music = 0;                                                                             /* g644 */

    /* ===================== g556-565 oficina ocupada, monitor forzado ===================== */
    if (every(c, 490)) c->office_occupied = 0;                                                                  /* g556 */
    if (AT(OF, R_OFFICE) || AT(OB, R_OFFICE) || AT(OC, R_OFFICE) || AT(NF, R_OFFICE)) c->office_occupied = 1;   /* g557-560 */
    if (every(c, 10000) && c->viewing > 0 &&
        (AT(OF, R_OFFICE) || AT(OB, R_OFFICE) || AT(OC, R_OFFICE) || AT(NF, R_OFFICE))) c->drop_everything = 1; /* g561-564 */
    if (AT(NB, R_GOTYOU) && c->viewing > 0 && every(c, 10000) && c->being_attacked == 0) c->being_attacked = ATK_NB; /* g565 */

    /* ===================== g571-574 Mangle ===================== */
    if (AT(NX, R_GOTYOU) && c->viewing > 0 && every(c, 1000) && rnd(c, 20) == 1) E_(NX).v6 = 1;                /* g573 */
    {
        int cond = (AT(NX, R_GOTYOU) && E_(NX).v6 == 1 && c->viewing == 0);
        if (cond && !c->p_mangle_gy && c->being_attacked == 0) c->being_attacked = ATK_NX;                      /* g574 */
        c->p_mangle_gy = cond;
    }

    /* ===================== g588-594 elegir camino / con mascara en 'got you box' ===================== */
    if (every(c, 1000)) c->decide_path = rnd(c, 2) + 1;                                                         /* g588 */
    if (AT(OX, R_HALL1) && c->hall_light == 1) { E_(OX).v3 = 0; E_(OX).v9++; }                                  /* g589 */
    if (AT(OF, R_GOTYOU) && c->mask_v0 == 2 && every(c, 1000) && rnd(c, 10) == 1) {                             /* g591 */
        goto_room(c, OF, R_CAM7); c->got_you_stage = 0; E_(OF).v1 = 500;
    }
    if (AT(OB, R_GOTYOU) && c->mask_v0 == 2 && every(c, 1000) && rnd(c, 10) == 1) {                             /* g592 */
        c->got_you_stage = 0; goto_room(c, OB, R_CAM7); E_(OB).v1 = 500;
    }
    if (AT(OC, R_GOTYOU) && c->mask_v0 == 2 && every(c, 1000) && rnd(c, 10) == 1) {                             /* g593 */
        c->got_you_stage = 0; goto_room(c, OC, R_CAM4); E_(OC).v1 = 500;
    }
    if (AT(NF, R_GOTYOU) && c->mask_v0 == 2 && every(c, 1000) && rnd(c, 10) == 1) {                             /* g594 */
        c->got_you_stage = 0; goto_room(c, NF, R_CAM9); E_(NF).v1 = 500;
    }
    /* g134: Toy Freddy en el pasillo y mascara: 1/10 por segundo vuelve al escenario */
    if (c->viewing == 0 && c->lit == 0 && AT(NF, R_HALL2) && c->mask_v0 == 2 && every(c, 1000) && rnd(c, 10) == 1)
        goto_room(c, NF, R_CAM9);

    /* ===================== Toy Chica en la boca del ducto (g303-304, g735-739) ===================== */
    {
        int in_nc = AT(NC, R_OFFICE);
        if (in_nc && !c->p_nc_office) E_(NC).v8 = 0;                                                            /* g737 */
        c->p_nc_office = in_nc;
        if (in_nc && every(c, 1000)) E_(NC).v8++;                                                               /* g738 */
        if (in_nc && c->mask_v0 == 2 && every(c, 1000) && rnd(c, 10) == 1) { goto_room(c, NC, R_CAM7); E_(NC).v8 = 0; } /* g303 */
        if (AT(NC, R_OFFICE) && c->mask_v0 == 2 && E_(NC).v12 >= 5) { goto_room(c, NC, R_CAM7); E_(NC).v8 = 0; E_(NC).v12 = 0; } /* g304 */
        if (AT(NC, R_OFFICE) && E_(NC).v8 > 5 && c->viewing > 0) goto_room(c, NC, R_GOTYOU);                     /* g739 */
        /* Toy Chica en 'got you box': mismo ataque que el resto al bajar el monitor (g431) */
    }

    /* ===================== g605-620 Golden Freddy ===================== */
    if (c->yellowbear && c->mask_v0 == 2) { c->yellowbear_v0 = 1; c->yellowbear = 0; }                          /* g610 */
    if (c->yellowbear && c->flip_up_anim > 0 && c->yellowbear_v0 == 0) { c->yellowbear = 0; c->gold_v0 = 101; }  /* g611 */
    if (c->yellowbear && c->hall_light == 1 && c->yellowbear_v0 == 0) { c->yellowbear = 0; c->gold_v0 = 101; }   /* g612 */
    if (c->gold_v1 == 1 && c->hall_light == 1 && anyone_at_hall_for_golden(c) && c->hall_movement == 0) c->gold_v0++;  /* g613 */
    if (c->ai[GF] > 0 && c->hall_light == 0 && every(c, 1000)) c->gold_v1 = rnd(c, 10);                         /* g615 */
    if (c->gold_v1 != 1 && !c->p_gold_v1_ne1) c->gold_v0 = 0;                                                   /* g686 */
    c->p_gold_v1_ne1 = (c->gold_v1 != 1);
    if (c->viewing == 0 && !c->p_viewing0) E_(OF).v25 = 0;                                                      /* g619 */
    if (c->viewing > 0 && every(c, 1000)) E_(OF).v25++;                                                         /* g620 */
    c->p_viewing0 = (c->viewing == 0);

    /* ===================== g645-646 / g693-695 'D' de Foxy ===================== */
    if (c->in_danger == 0 && every(c, 1000)) E_(OX).v3++;                                                       /* g645 */
    if (c->in_danger == 0 && c->mask_v0 == 2 && !AT(BB, R_OFFICE) && !AT(NC, R_OFFICE) && !AT(NB, R_OFFICE) &&
        !AT(NX, R_OFFICE) && every(c, 1000)) E_(OX).v3++;                                                       /* g646 */
    if (every(c, 500) && AT(OX, R_CAM8) && c->hall_light == 1 && E_(OX).v3 > 0) E_(OX).v3--;                    /* g685 */
    if (AT(OX, R_HALL1) && c->hall_light == 1) E_(OX).v1 = 50;                                                  /* g676 */
    if (E_(OX).v9 > 100 * c->night && c->lit == 0 && c->hall_light == 0 && E_(OX).v1 == 0) {                    /* g667 */
        E_(OX).v9 = 0; goto_room(c, OX, R_CAM8); E_(OX).v2 = 0; E_(OX).v0 = 0; E_(OX).v3 = 0;
        c->hall_movement = 300; E_(OX).v1 = 500 + rnd(c, 500);
    }
    if (c->night == 1 && every(c, 1000)) E_(OX).v3 = 0;                                                         /* g693 */
    if (c->night == 2 && c->tod == 12 && every(c, 1000)) E_(OX).v3 = 0;                                         /* g694-695 */

    /* ===================== g650-684 topes de IA ===================== */
    for (i = 0; i < N_ANIM; i++) if (c->ai[i] > ai_cap(i)) c->ai[i] = ai_cap(i);

    /* ===================== g696-702 'hall movement' ===================== */
    for (i = 0; i < N_ANIM; i++) {
        int inhall = (E_(i).pos == R_HALL1 || E_(i).pos == R_HALL2);
        if ((i == OF || i == OB || i == NF || i == NC || i == NX || i == OX) && inhall && !c->p_hall[i]) c->hall_movement = 300;
        c->p_hall[i] = inhall;
    }
    if (c->hall_movement > 0) c->hall_movement--;                                                               /* g702 */

    /* ===================== g742 contador de mascara de Toy Chica / Mangle / BB ===================== */
    if (c->mask_v0 == 2 && every(c, 1000)) { E_(NC).v12++; E_(NX).v12++; E_(BB).v12++; }
    /* g608: linterna sobre el Puppet fuera de su caja lo frena */
    if (E_(SP).pos == c->your_view && E_(SP).pos != R_CAM11 && c->viewing > 0 && c->lit == 1) E_(SP).v1 = 10;
    /* g746: con la mascara puesta no se ve el monitor */
    if (c->mask_v0 == 2 && c->viewing > 0) c->viewing = 0;

    /* ===================== easter eggs (g626-631, g704) ===================== */
    if (c->flip_down_anim > 0 && c->flip_down_v2 == 0) {                                                        /* g628-629 */
        c->flip_down_v2 = 1;
        if (rnd(c, 1000000) == 1 && !c->rare_rwq) { c->rare_rwq = 1; c->rwq_frames = 0; }
    }
    if (c->rare_rwq) {
        c->rwq_frames++;
        if (c->lit == 1) c->rare_rwq = 0;                                                                       /* g630 */
        else if (c->rwq_frames >= 240) { c->endgame = 1; c->rare_rwq = 0; }                                     /* g627 */
    }
    if (c->viewing == 0 && c->p_viewing_dn == 0) {                                                              /* g631 / g704 */
        c->random_image = rnd(c, 1000);
        c->rare_jj = (c->random_image == 9);
    }
    if (c->viewing > 0 || c->in_danger > 0) c->rare_jj = 0;
    c->p_viewing_dn = (c->viewing == 0);
    c->p_viewing_up = (c->viewing > 0);
    if (c->night == 7 && (c->viewing == 8 || c->viewing == 9)) c->static_frames = 5;                            /* g648-649 */
}

}  // namespace f2
