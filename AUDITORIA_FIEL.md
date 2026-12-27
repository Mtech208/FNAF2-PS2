# Auditoría de fidelidad: port PS2 vs. volcado real (frame_03.txt)

Método: lectura estática del código C++ contra el volcado de eventos. No se compiló para PS2 ni se ejecutó
(solo se validó la sintaxis de `game.cpp` en host con stubs de gsKit). Ninguna constante sale de memoria.

## 1. Confirmado IDÉNTICO al original
| Qué | Evidencia |
|---|---|
| Reloj: 1 hora = 70 s (`AM >= 70`, +1/s) | grupos 482-485 |
| Tirada de activación cada 5 s: `Random(20)+1 <= IA` | grupos 197-207 |
| Mangle y BB: `Random(20) < IA` (misma probabilidad) | grupos 205-206 |
| Foxy: `(21+Random(5)) - D <= IA` | grupo 201 |
| Tabla de IA noches 1-6 (todas las filas) | grupos 516-527 |
| Custom Night: IA tomada de los contadores | grupo 621 |
| Puppet por noche: 1/5/8/9/10/15/15 | grupos 636-642 |
| Golden Freddy: `(Random(N)+1)/N`, N=1000/100/10; N6 2AM = 3 | grupos 519-526 |
| Topes: BB 15, Foxy 17, Golden 10 | grupos 650, 684, ~4270 |
| Rutas: Old Freddy, Old Bonnie, Old Chica, Toy Freddy | grupos 238-252, 284-287 |

## 2. DIVERGENCIAS confirmadas (con grupo)
| # | Port | Original | Estado |
|---|---|---|---|
| 1 | RNG con semilla fija | Random() de Fusion | **Corregido** (`game_rng_stir`) |
| 2 | Bloque duplicado/llave mal puesta en `ai_office_frame` | n/a (bug de edición) | **Corregido** |
| 3 | Foxy pasa por Main Hall | cam 8 → hall stage 1 directo (g253) | **Corregido** |
| 4 | Foxy ataca con temporizador fijo 14-24 s (inventado) | Ataca en la siguiente activación con luz apagada (g213, g254) | **Corregido** |
| 5 | Foxy: D se reinicia al encender linterna en cualquier lado | Solo con Foxy en el pasillo y luz encendida (g589) | **Corregido** |
| 6 | Foxy: D no se reinicia al activarse | `v3 = 0` al activarse (g201) y al entrar al pasillo (g253) | **Corregido** |
| 7 | Foxy se retira al llegar al umbral aunque la luz siga encendida | Retira solo con luz apagada, v1 == 0; luego v1 = 500+Random(500) (g667) | **Corregido** |
| 8 | Foxy: D suma siempre | Solo si `in danger == 0` (g645) | **Corregido** (aprox., ver TODO) |
| 9 | Balloon Boy: Game Area → 3 pasos invisibles → ducto izq. | cam10 → cam7 → cam3 → cam01 → cam5 → oficina (g277-281) | **Pendiente** (requiere arte por sala) |
| 10 | Toy Bonnie: PR3 → PR2 (salta PR4) | cam3 → cam4 → cam2 → cam6 (g288-292) | **Pendiente** |
| 11 | Toy Chica: Main Hall → PR1 directo | cam7 → hall stage 1 → cam01 → cam5 (g295-299) | **Pendiente** |
| 12 | Mangle sin bucle PR1 | En cam 2 elige cam 6 o cam 01 según `decide path` (g260-263) | **Pendiente** |
| 13 | Old Freddy sin `decide path` ni retirada con máscara | g240-242 | **Pendiente** |
| 14 | Golden Freddy: aparece en la oficina con temporizador por segundo | Cada 5 s, `Random(20) < IA`, con cámara abierta y sin yellowbear ni flip: crea `yellowbear` (g200, 609-612) | **Pendiente** |
| 15 | Salida de la oficina: destinos y cooldown propios | Vuelven a su sala inicial; cooldown `Random(500)/noche` frames (g402-419) | **Por verificar** |
| 16 | Entrada a la oficina: el port baja el monitor a la fuerza | Old Bonnie/Chica/Freddy, Toy Freddy, Mangle, BB entran con `viewing > 0` (g243,248,252,262,281,287) | **Por verificar** |
| 17 | Puppet no ataca con linterna (invento) | No aparece en el volcado revisado | **Por verificar** (no revisé el grupo del Puppet a fondo) |

## 3. TODO(verificar) abiertos
- El volcado no bloquea a Foxy en N1 ni N2 12AM (el port sí). Con IA 0, D alto lo activa igualmente.
- `in danger` se aproximó como "alguien en AI_OFFICE_*"; real: grupos 307-311, 354.
- Mask: el extra de D exige que ninguno de BB/Toy Chica/Toy Bonnie/Mangle esté en `in office` (g646); el port usa otra definición.
- Frame rate de Fusion y conversión de `EVERY` a frames sin comprobar.
- `CND_CMPVAR` fue inferido por el extractor; verificar contra comportamiento.

## 4. Siguiente orden sugerido
1. Rutas BB / Toy Bonnie / Toy Chica / Mangle (9-12): confirmar qué arte por sala existe.
2. Golden Freddy (14) y Puppet (17).
3. Entrada/salida de la oficina (15-16).
4. Rendimiento PS2 real: precargar los 16 frames de jumpscare y partir las texturas de 1024×512.
