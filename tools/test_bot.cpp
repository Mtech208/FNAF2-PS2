/* Bot "competente" sobre el nucleo: comprueba que las noches se pueden ganar y mide la dificultad. */
#include "fnaf2_core.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
using namespace f2;
static int threat_close(const Core& c) {   /* algo en la oficina o en la boca de un ducto */
    for (int a = 0; a < N_ANIM; a++) { if (a == PP || a == GF) continue; int p = c.e[a].pos;
        if (p == R_OFFICE || p == R_GOTYOU) return 1; }
    return 0;
}
int main() {
    for (int night = 1; night <= 6; night++) {
        int win = 0, N = 60; int killer[16] = {0};
        for (unsigned seed = 1; seed <= (unsigned)N; seed++) {
            Core c; init(&c, night, 0, seed * 7919u);
            Input in; unsigned t = 0; int wait_idle = 0;
            while (!c.finished && !c.being_attacked && t < 60u * 430) {
                memset(&in, 0, sizeof(in)); t++;
                int worn = (c.mask_v0 == 1 || c.mask_v0 == 2);
                int danger = c.in_danger || c.got_you_stage == 1;
                int vent_threat = (c.e[NC].pos == R_OFFICE || c.e[NB].pos == R_OFFICE || c.e[NX].pos == R_OFFICE || c.e[BB].pos == R_OFFICE);
                if (c.viewing == 0 && !worn && (danger || vent_threat || c.yellowbear)) in.mask = 1;
                else if (worn && c.viewing == 0 && !danger && !vent_threat && c.yellowbear == 0 && c.blackout_v0 == 0 && t % 4 == 0 && c.flip_v1 == 0) in.mask = 1;
                else if (!worn && c.viewing == 0 && c.flip_v0 == 0 && c.in_danger == 0 && !c.yellowbear) {
                    if (c.e[OX].pos == R_HALL1) in.light = 1;                       /* Foxy: linterna al pasillo */
                    else if (c.music < 1100 || (t % 600) == 0) in.monitor = 1;      /* subir a girar la caja */
                    else if ((t % 300) == 0 && c.e[SP].v18 < 3) in.monitor = 1;
                }
                if (c.viewing > 0) {
                    if (c.viewing != 11 && c.flip_v0 == 2 && c.flip_up_anim == 0) in.cam_select = 11;
                    if (c.viewing == 11 && c.music < 1900) in.wind = 1;
                    if (c.music >= 1800 && (t % 240) == 0 && c.viewing == 11) in.monitor = 1;       /* bajar */
                    if (c.e[OB].pos == R_OFFICE || c.e[OC].pos == R_OFFICE || c.e[OF].pos == R_OFFICE) in.monitor = 1;
                    if (c.e[BB].pos == R_CAM5 || c.e[NX].pos == R_CAM6) { in.monitor = ((t % 20) == 0); }
                }
                step(&c, &in);
                if (getenv("BOTTRACE") && night == atoi(getenv("BOTTRACE")) && seed == 1 && ((getenv("BOTFINE") && t < 400 && t % 6 == 0) || (!getenv("BOTFINE") && t % 300 == 0))) printf("   t=%us music=%d view=%d mask=%d flip=%d fv1=%d danger=%d wind=%d mon=%d\n", t/60, c.music, c.viewing, c.mask_v0, c.flip_v0, c.flip_v1, c.in_danger, in.wind, in.monitor);
            }
            if (c.finished) win++; else killer[c.being_attacked]++;
            if (getenv("BOTDBG") && !c.finished && seed==1) printf("  [N%d seed1] muere t=%us atk=%d music=%d v18=%d viewing=%d mask=%d flip=%d danger=%d SP.pos=%d\n", night, t/60, c.being_attacked, c.music, c.e[SP].v18, c.viewing, c.mask_v0, c.flip_v0, c.in_danger, c.e[SP].pos);
        }
        printf("Noche %d: %d/%d sobrevividas  muertes:", night, win, N);
        const char* nm[16] = {0}; nm[1]="WFreddy"; nm[2]="WBonnie"; nm[3]="WChica"; nm[4]="Foxy"; nm[5]="TBonnie"; nm[6]="TChica"; nm[7]="TFreddy"; nm[8]="Mangle"; nm[9]="Puppet"; nm[12]="Golden";
        for (int k = 1; k < 16; k++) if (killer[k]) printf(" %s=%d", nm[k] ? nm[k] : "?", killer[k]);
        printf("\n");
    }
}
