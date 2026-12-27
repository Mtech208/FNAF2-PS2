/* Pruebas del nucleo fnaf2_core en el PC:  g++ -std=c++11 -Iinclude tools/test_core.cpp src/game/fnaf2_core.cpp && ./a.out */
#include "fnaf2_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
using namespace f2;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLA %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static Input idle() { Input i; memset(&i, 0, sizeof(i)); return i; }
static void run(Core* c, int frames, Input in) { for (int i = 0; i < frames; i++) { step(c, &in); in.monitor = in.mask = in.cam_select = 0; } }
static void raise_monitor(Core* c) { Input in = idle(); in.monitor = 1; step(c, &in); run(c, F2_UNKNOWN_FLIP_UP + 2, idle()); }
static void lower_monitor(Core* c) { Input in = idle(); in.monitor = 1; step(c, &in); run(c, 3, idle()); run(c, F2_UNKNOWN_FLIP_DOWN + 3, idle()); }
static void mask_on(Core* c) { Input in = idle(); in.mask = 1; step(c, &in); run(c, F2_UNKNOWN_MASK_DOWN + 3, idle()); }

static void warm(Core* c){ Input z=idle(); for(int i=0;i<3;i++) step(c,&z); }
static void t_ai_tables() {
    Core c;
    int exp[7][11] = {0}; (void)exp;
    init(&c, 1, 0, 1);  CHECK(c.ai[SP] == 1 && c.ai[OX] == 0 && c.ai[GF] == 0, "N1 inicio");
    init(&c, 3, 0, 1);  CHECK(c.ai[OB] == 1 && c.ai[BB] == 1 && c.ai[OC] == 1 && c.ai[OX] == 2 && c.ai[SP] == 8, "N3 inicio");
    CHECK(c.ai[GF] == 0, "GF debe ser 0 antes de la noche 6 (g625)");
    init(&c, 5, 0, 1);  CHECK(c.ai[NF] == 5 && c.ai[OF] == 2 && c.ai[NX] == 1 && c.ai[BB] == 5 && c.ai[OX] == 5 && c.ai[NB] == 2 && c.ai[NC] == 2 && c.ai[SP] == 10, "N5 inicio");
    int g6 = 0; for (unsigned s = 1; s < 2000; s++) { init(&c, 6, 0, s); if (c.ai[GF]) g6++; }
    CHECK(g6 > 100 && g6 < 300, "N6 GF=1 con prob ~10%% (%d/2000)", g6);
    int custom[N_ANIM]; for (int i = 0; i < N_ANIM; i++) custom[i] = 20;
    init(&c, 7, custom, 1);
    CHECK(c.ai[OF] == 15 && c.ai[OX] == 17 && c.ai[GF] == 10 && c.ai[NX] == 15 && c.ai[BB] == 15, "topes en Custom (15/17/10)");
    CHECK(c.ai[SP] == 15, "Puppet custom 15");
    init(&c, 6, 0, 1); c.tod = 2; // hora 2 AM noche 6
    run(&c, 1, idle());
}
static void t_clock() {
    Core c; init(&c, 1, 0, 7); for (int i = 0; i < N_ANIM; i++) c.ai[i] = 0; c.e[SP].v18 = -100000;
    int f = 0; while (!c.finished && f < 60 * 500) { { Input z = idle(); step(&c, &z); } f++; }
    CHECK(c.finished && f >= 60 * 419 && f <= 60 * 421, "noche dura 420 s (%d frames)", f);
}
static void t_hours_ai() {
    Core c; init(&c, 2, 0, 3); for (int i = 0; i < N_ANIM; i++) c.ai[i] = 0; c.am_sec = 69;
    for (int f = 0; f < 60 * 3; f++) { Input in = idle(); step(&c, &in); }
    CHECK(c.tod == 1 && c.ai[NF] == 2 && c.ai[NB] == 3 && c.ai[OX] == 1 && c.ai[BB] == 3 && c.ai[NX] == 3 && c.ai[NC] == 3, "N2 1AM");
}
static void t_bonnie_route() {
    Core c; init(&c, 1, 0, 11); warm(&c);
    int expect[] = { R_CAM7, R_HALL1, R_CAM1, R_CAM5 };
    c.your_view = R_CAM12;                      /* que no lo estes mirando */
    for (int k = 0; k < 4; k++) {
        c.e[OB].v0 = 1; c.e[OB].v1 = 0;
        run(&c, 3, idle());
        CHECK(c.e[OB].pos == expect[k], "Bonnie paso %d -> %d (esperado %d)", k, c.e[OB].pos, expect[k]);
    }
    /* en CAM5 espera a que mires el monitor (g248) */
    c.e[OB].v0 = 1; run(&c, 3, idle());
    CHECK(c.e[OB].pos == R_CAM5, "Bonnie espera en el ducto con el monitor abajo");
    raise_monitor(&c); c.e[OB].v0 = 1; run(&c, 3, idle());
    CHECK(c.e[OB].pos == R_OFFICE, "Bonnie entra con el monitor arriba (pos=%d)", c.e[OB].pos);
}
static void t_order() {
    Core c; init(&c, 1, 0, 5);
    c.your_view = R_CAM12;
    c.e[OF].v0 = 1; run(&c, 3, idle());
    CHECK(c.e[OF].pos == R_CAM8, "Freddy no se mueve si Bonnie y Chica siguen en CAM8");
    c.e[OB].pos = R_CAM1; c.e[OC].pos = R_CAM1; c.e[OF].v0 = 1; run(&c, 3, idle());
    CHECK(c.e[OF].pos == R_CAM7, "Freddy sale cuando se van");
    init(&c, 1, 0, 5); c.your_view = R_CAM12;
    c.e[NF].v0 = 1; run(&c, 3, idle());
    CHECK(c.e[NF].pos == R_CAM9 && c.e[NF].v0 == 0, "Toy Freddy cancelado mientras Toy Chica este en CAM9 (g216)");
    c.e[NC].v0 = 1; run(&c, 3, idle());
    CHECK(c.e[NC].pos == R_CAM9 && c.e[NC].v0 == 0, "Toy Chica cancelada mientras Toy Bonnie siga en CAM9");
}
static void t_time_allowed() {
    for (int night = 1; night <= 7; night++) {
        int allowed[] = {0,100,80,60,55,50,50,45};
        Core c; init(&c, night, 0, 9); for (int i = 0; i < N_ANIM; i++) c.ai[i] = 0; warm(&c);
        raise_monitor(&c);
        c.e[OB].pos = R_OFFICE; c.office_occupied = 1;
        Input in = idle(); in.monitor = 1; step(&c, &in); run(&c, 2, idle()); /* bajar: drop se consume el frame siguiente */
        run(&c, F2_UNKNOWN_FLIP_DOWN + 3, idle());
        CHECK(c.viewing == 0 && c.in_danger == 1, "N%d: en peligro al bajar el monitor (view=%d danger=%d)", night, c.viewing, c.in_danger);
        int n = 0; while (c.got_you_stage == 1 && n < 500) { run(&c, 1, idle()); n++; }
        n += F2_UNKNOWN_FLIP_DOWN + 3 + 3 - 1;
        CHECK(n >= allowed[night] - 3 && n <= allowed[night] + 3, "N%d ventana de mascara %d (esperado ~%d)", night, n, allowed[night]);
        CHECK(c.got_you_stage == 2, "sin mascara -> etapa 2");
    }
}
static void t_mask_save() {
    Core c; init(&c, 1, 0, 9); for (int i = 0; i < N_ANIM; i++) c.ai[i] = 0; warm(&c);
    raise_monitor(&c); c.e[OC].pos = R_OFFICE; c.office_occupied = 1;
    Input in = idle(); in.monitor = 1; step(&c, &in); run(&c, F2_UNKNOWN_FLIP_DOWN + 5, idle());
    mask_on(&c);
    CHECK(c.mask_v0 == 2 && c.got_you_stage == 0, "mascara a tiempo salva (stage=%d)", c.got_you_stage);
    run(&c, 400, idle());
    CHECK(c.e[OC].pos == R_CAM4 && c.in_danger == 0, "tras el apagon (300 f) Chica vuelve a PR4 (pos=%d)", c.e[OC].pos);
    CHECK(c.being_attacked == 0, "sin ataque");
}
static void t_foxy() {
    Core c; init(&c, 3, 0, 4);
    c.e[OX].pos = R_HALL1;
    Input in = idle(); in.light = 1;
    int n = 0; while (c.e[OX].pos == R_HALL1 && n < 2000) { step(&c, &in); n++; if (n > 40 && !in.light) {} }
    /* con la luz siempre encendida Foxy no se va: la retirada exige luz apagada (g667) */
    CHECK(c.e[OX].pos == R_HALL1 && c.e[OX].v9 > 300, "Foxy aguanta mientras la luz sigue (v9=%d)", c.e[OX].v9);
    in.light = 0; n = 0; while (c.e[OX].pos == R_HALL1 && n < 300) { step(&c, &in); n++; }
    CHECK(c.e[OX].pos == R_CAM8, "al soltar la luz con v9>300 se retira a CAM8 (pos=%d)", c.e[OX].pos);
    CHECK(c.e[OX].v1 >= 400, "cooldown 500+rnd(500) (v1=%d)", c.e[OX].v1);
}
static void t_foxy_kill() {
    Core c; init(&c, 4, 0, 4);
    c.e[OX].pos = R_HALL1; c.e[OX].v0 = 2;
    run(&c, 5, idle());
    CHECK(c.e[OX].pos == R_GOTYOU, "Foxy con la luz apagada pasa a got-you (pos=%d)", c.e[OX].pos);
    int n = 0; while (!c.being_attacked && n < 700) { run(&c, 1, idle()); n++; }
    CHECK(c.being_attacked == ATK_OX && n <= 600, "ataca en el siguiente tick de 10 s (n=%d)", n);
}
static void t_roll_rate() {
    /* P(activacion cada 5 s) = AI/20 */
    for (int ai = 1; ai <= 15; ai += 7) {
        int hit = 0, N = 20000;
        Core c; init(&c, 1, 0, 123);
        for (int k = 0; k < N; k++) { if (rnd(&c, 20) + 1 <= ai) hit++; }
        double p = (double)hit / N; CHECK(p > (double)ai / 20 - 0.02 && p < (double)ai / 20 + 0.02, "rate IA %d: %.3f", ai, p);
    }
}
static void t_golden() {
    Core c; int custom[N_ANIM] = {0}; custom[GF] = 10; init(&c, 7, custom, 3); warm(&c);
    raise_monitor(&c);
    int got = 0; for (int f = 0; f < 60 * 120 && !got; f++) { Input in = idle(); step(&c, &in); if (c.yellowbear) got = 1; }
    CHECK(got, "GF crea yellowbear con la camara arriba");
    /* subir el monitor otra vez con yellowbear = ataque (g611) */
    Input in = idle(); in.monitor = 1; step(&c, &in); run(&c, 5, idle());
    lower_monitor(&c);
    if (c.yellowbear) { Input in2 = idle(); in2.monitor = 1; step(&c, &in2); run(&c, 5, idle()); }
}
static void t_puppet() {
    Core c; init(&c, 6, 0, 8);
    c.music = 0;
    int f = 0; while (c.e[SP].v18 < 3 && f < 60 * 120) { run(&c, 1, idle()); f++; }
    CHECK(c.e[SP].v18 == 3, "Puppet sale de la caja con la musica en 0");
    int steps = 0; while (c.e[SP].pos != R_OFFICE && f < 60 * 300) { run(&c, 1, idle()); f++; }
    CHECK(c.e[SP].pos == R_OFFICE || c.being_attacked == ATK_SP, "Puppet llega a la oficina");
}
static void t_fuzz() {
    for (unsigned seed = 1; seed <= 200; seed++) {
        Core c; int custom[N_ANIM]; for (int i = 0; i < N_ANIM; i++) custom[i] = (seed * (i + 3)) % 21;
        init(&c, 1 + seed % 7, custom, seed);
        unsigned r = seed * 2654435761u;
        for (int f = 0; f < 60 * 420 && !c.finished && !c.being_attacked; f++) {
            r = r * 1664525u + 1013904223u;
            Input in; memset(&in, 0, sizeof(in));
            in.monitor = ((r >> 8) & 0x7f) == 0; in.mask = ((r >> 15) & 0x7f) == 0;
            in.cam_select = ((r >> 3) & 0x3f) == 0 ? 1 + ((r >> 20) % 12) : 0;
            in.light = (r >> 24) & 1; in.vent_left = ((r >> 25) & 0x1f) == 0; in.vent_right = ((r >> 27) & 0xf) == 0;
            in.wind = ((r >> 29) & 1);
            step(&c, &in);
            for (int a = 0; a < N_ANIM; a++) {
                int p = c.e[a].pos;
                if (!((p >= 0 && p <= 12) || (p >= 20 && p <= 23))) { CHECK(0, "pos invalida %d anim %d", p, a); return; }
                if (c.e[a].v1 < 0 || c.e[a].v1 > 6000) { CHECK(0, "v1 fuera de rango %d", c.e[a].v1); return; }
            }
            if (c.viewing < 0 || c.viewing > 12 || c.battery < 0 || c.music < 0 || c.music > 2000) { CHECK(0, "contador fuera de rango"); return; }
        }
    }
    CHECK(1, "fuzz ok");
}
int main() {
    t_ai_tables(); t_clock(); t_hours_ai(); t_bonnie_route(); t_order(); t_time_allowed(); t_mask_save();
    t_foxy(); t_foxy_kill(); t_roll_rate(); t_golden(); t_puppet(); t_fuzz();
    printf("%d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
