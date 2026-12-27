#ifndef FNAF2_CORE_H
#define FNAF2_CORE_H
/* ============================================================================
 * fnaf2_core - Logica de la noche de FNaF 2 transcrita del volcado de eventos
 * (fnaf2_eventos_dump/frame_03.txt, "Frame 1" = la noche).
 *
 * Sin dependencias de PS2: se compila igual en el PC (tools/test_core.cpp) para
 * comprobar la logica sin hardware. Un "frame" = 1/60 s.
 *
 * Cada bloque de step() lleva el numero de grupo del volcado (gNNN) del que sale.
 * Los nombres internos del original se conservan:
 *   old = Withered (O: Freddy/Bonnie/Chica/Foxy), new = Toy (N: Freddy/Bonnie/Chica),
 *   new foxy = Mangle, sockpuppet = Puppet, paper pals = Paperpals.
 * Valores alterables del original: v0 estado (0 quieto,1 activado,2 "moviendose"),
 * v1 enfriamiento (frames), v2 "acaba de moverse" (10 frames), v3 = D de Foxy.
 *
 * CONSTANTES NO PRESENTES EN EL VOLCADO (estan en propiedades de objetos / animaciones
 * y hay que sacarlas del .exe; ver los #define marcados UNKNOWN_*):
 * ========================================================================== */

#define F2_FPS                 60
#define F2_UNKNOWN_STUN_TIME   400   /* valor inicial real del contador 'stun time' (obj 176 en .exe: 400) */
#define F2_UNKNOWN_FLIP_UP     11    /* frames reales de 'flip animation' (animations.csv: 11) */
#define F2_UNKNOWN_FLIP_DOWN   11    /* frames reales de 'flip down' (animations.csv: 11) */
#define F2_UNKNOWN_MASK_DOWN   9     /* frames reales de 'mask come down' (animations.csv: 9) */
#define F2_UNKNOWN_MASK_UP     11    /* frames reales de 'mask up' (animations.csv: 11) */
#define F2_UNKNOWN_TB_SLIDE    300   /* 'Active 19' (obj 139: 115 pasos CMovePath, 1512px@50 + 427px@3) */

namespace f2 {

/* Orden = enum animatronic_id_t del port: TF TB TC MANGLE BB WF WB WC WX PUPPET GOLDEN */
enum Anim {
    NF = 0,  /* new freddy  = Toy Freddy   */
    NB = 1,  /* new bonnie  = Toy Bonnie   */
    NC = 2,  /* new chica   = Toy Chica    */
    NX = 3,  /* new foxy    = Mangle       */
    BB = 4,  /* balloon boy                */
    OF = 5,  /* old freddy  = W. Freddy    */
    OB = 6,  /* old bonnie  = W. Bonnie    */
    OC = 7,  /* old chica   = W. Chica     */
    OX = 8,  /* old foxy    = W. Foxy      */
    SP = 9,  /* sockpuppet  = Puppet       */
    GF = 10, /* golden freddy ('golden' + 'yellowbear') */
    PP = 11, /* paper pals (adorno de PR4) */
    N_ANIM = 12
};

/* Posiciones. 1..12 = CAM 01..12 (numeracion del original; CAM5 = ducto izq., CAM6 = ducto der.) */
enum Room {
    R_NONE = 0,
    R_CAM1 = 1, R_CAM2, R_CAM3, R_CAM4, R_CAM5, R_CAM6, R_CAM7, R_CAM8, R_CAM9, R_CAM10, R_CAM11, R_CAM12,
    R_HALL1 = 20,   /* 'hall stage 1' (pasillo, lejos) */
    R_HALL2 = 21,   /* 'hall stage 2' (pasillo, cerca) */
    R_OFFICE = 22,  /* 'in office'   (ante ti / en la boca del ducto) */
    R_GOTYOU = 23   /* 'got you box' (zona de ataque) */
};

/* 'being attacked by' */
enum Attacker {
    ATK_NONE = 0, ATK_OF = 1, ATK_OB = 2, ATK_OC = 3, ATK_OX = 4, ATK_NB = 5, ATK_NC = 6,
    ATK_NF = 7, ATK_NX = 8, ATK_SP = 9, ATK_GF = 12
};

struct Input {
    int monitor;      /* 1 = flanco: tocar el boton del monitor (subir/bajar) */
    int mask;         /* 1 = flanco: tocar el boton de la mascara (poner/quitar) */
    int cam_select;   /* 0 = nada, 1..12 = cambiar de camara (solo con monitor arriba) */
    int light;        /* linterna (Ctrl) mantenida */
    int vent_left;    /* luz del ducto izquierdo mantenida */
    int vent_right;   /* luz del ducto derecho mantenida */
    int wind;         /* mantener sobre el boton de la caja de musica (solo CAM 11) */
};

struct Ent {              /* un animatronico del original */
    int pos;              /* Room */
    int v0, v1, v2, v3;   /* ver arriba */
    int v6, v7, v8, v12;  /* contadores auxiliares del original */
    int v9, v18, v25;     /* Foxy luz / Puppet etapa de caja / Freddy tiempo con monitor */
};

struct Core {
    /* --- tiempo --- */
    unsigned frame;
    int night;            /* 1..6, 7 = Custom Night */
    int tod;              /* 'time of the night': 12,1,2,3,4,5,(6=fin) */
    int am_sec;           /* 'AM' v0: segundos de la hora actual (0..69) */
    int finished;         /* llego a las 6 AM */

    /* --- IA --- */
    int ai[N_ANIM];       /* contadores '<x> AI' */
    int custom_ai[N_ANIM];

    Ent e[N_ANIM];

    /* --- contadores del original --- */
    int viewing;          /* 0 = oficina, 1..12 camara */
    int last_viewed;
    int your_view;        /* camara donde esta el objeto 'your view' (1..12) */
    int lit;              /* 'lit?' */
    int hall_light;       /* 'viewing hall light' */
    int hall_movement;
    int in_danger, got_you_stage, time_left, time_allowed;
    int blackout_v0, blackout_v2;
    int check_and_move;
    int being_attacked;   /* Attacker */
    int office_occupied;
    int decide_path;
    int battery;          /* 'battery life' (frames de linterna) */
    int music;            /* 'music button' v0 (0..2000) */
    int music_v1;
    int left_light, right_light;
    int drop_everything;

    /* --- monitor / mascara --- */
    int flip_v0, flip_v1;           /* 0 abajo,1 subiendo,2 arriba,3 bajando */
    int flip_up_anim, flip_down_anim;   /* frames restantes de las animaciones */
    int mask_v0;                    /* 0 fuera,1 poniendose,2 puesta,3 quitandose */
    int mask_anim;                  /* frames restantes de la animacion de mascara */

    /* --- Toy Bonnie 'Active 19' --- */
    int slide_anim;                 /* frames restantes (0 = no existe) */

    /* --- Golden Freddy --- */
    int yellowbear;                 /* 'yellowbear' existe */
    int yellowbear_v0;
    int gold_v0, gold_v1;           /* 'golden' v0 (contador pasillo), v1 (1 = visible en pasillo) */

    /* --- avisos para el render / audio (solo lectura) --- */
    int static_frames;              /* 'your view' v1: rafaga de estatica en la camara */
    int under_table;                /* 'freddy under table' visible (Toy Freddy en oficina) */
    int attack_frames;              /* 'attack animation' v0 */
    int rare_jj, rare_rwq;          /* easter eggs: JJ visible; RWQFSFASXC visible */
    int rwq_frames;
    int footsteps;                  /* algun animatronico acaba de moverse (v2>0) */
    int blackout_visible;           /* 'blackout' (parpadeo de la oficina) */
    int random_image;               /* 'random image' = Random(1000) al bajar el monitor */
    int first_cam_done;

    /* --- auxiliares internos (flancos NOTALWAYS) --- */
    int p_in_danger, p_blackout300, p_viewing0, p_ob_gy, p_nf_under, p_mask2, p_lit_mask;
    int p_tod, p_gold_v1_ne1, p_bb_gy, p_viewing_up, p_viewing_dn;
    int p_mangle_gy, p_nb_office, p_nc_office, p_hall[N_ANIM];
    int p_flip_down_exists;
    unsigned rng_s;
    int blip;                       /* 'blip': cambio de camara (rafaga corta) */
    int endgame;                    /* RWQFSFASXC cerro el juego (g627) */
    int bl_v1;                      /* 'blackout' v1 (parpadeo) */
    int flip_down_v2;               /* 'flip down' v2 (una tirada de RWQ por bajada) */
    int pad[2];
};

void init(Core* c, int night, const int* custom_ai /* N_ANIM ints o NULL */, unsigned seed);
void step(Core* c, const Input* in);

/* Utilidades para el port / tests */
int  rnd(Core* c, int n);            /* Random(n) de Fusion: 0..n-1 */
int  ai_cap(int anim);               /* 15 / Foxy 17 / Golden 10 */
const char* anim_name(int a);

}  // namespace f2
#endif
