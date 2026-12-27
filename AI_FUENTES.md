# Fuentes y estado de la logica (v4)

## Con fuente (notas de descompilacion pastebin GdMS7Qxy, wiki tecnica, moddb, guias de Steam)
- Tabla de IA por noche/hora, topes (15 / Foxy 17 / Golden 10), tirada rand(1..20) <= IA cada 5 s.
- Foxy: (21 + rand(0..5)) - D <= IA; D +1/s, a 0 al iluminar el pasillo; mascara innecesaria lo agita.
- Tiempo de linterna para que Foxy se vaya: 1.7 / 3.3 / 5 / 6.7 / 8.3 / 10 / 11.7 s (N1..N7).
- Rutas completas (con pasillo, Prize Corner y pasos invisibles de Balloon Boy).
- Withered Freddy/Bonnie/Chica y Toy Freddy: al llegar a la oficina bajan el monitor a la fuerza
  y hay 0.5 s para la mascara; Toy Freddy que falla "desaparece" y salta al subir el monitor.
- Toy Chica / Toy Bonnie / Mangle en el ducto: abrir el monitor sin mascara = jumpscare;
  con mascara cada 0.5 s hay 1/2 de que se vayan.
- Mascara en el pasillo: 1/10 por segundo de que Freddy (-> PR3) o Toy Freddy (-> Show Stage) se vayan.
- Puppet = 15 en los presets de Custom Night.

## Aproximado / sin verificar
- Temporizador de muerte de Foxy: solo N2 (20-24 s) y N5 (16-20 s) tienen fuente; el resto interpolado.
- Balloon Boy dentro de la oficina: se va al ponerte la mascara (tiempo real desconocido).
- Orden PR4/PR2 de Withered Chica (las fuentes se contradicen).
- Destinos al irse de Toy Chica/Toy Bonnie/Mangle: su posicion inicial.
- Golden Freddy: IA por noche corregida, pero su logica de aparicion es la anterior.
- Sin implementar: sonido 1/20 de Balloon Boy, apagon de Toy Bonnie al irse, figura visible
  del animatronico dentro de la oficina, Shadow Bonnie, 10% de salir tras atraparte con mascara.

## v5 - texturas
El GS de PS2 no direcciona texturas de mas de 1024 px de ancho. Las .gs2 de 1600x768 se dibujaban con
basura de VRAM. Ya van convertidas a 1024x512 dentro de assets_ps2/gfx/ (tex_196, 199, 211, 214, 320,
323, 376, 438, 496, 503, 505, 590, 591, 622). tools/fix_big_textures.py las regenera si hace falta.
