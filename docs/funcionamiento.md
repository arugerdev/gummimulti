# Cómo funciona

GummiMulti es un mod de UE4SS escrito en Lua, con una biblioteca pequeña en C++ para usar la red de Steam. Funciona con la compilación 14790811 del juego en Steam. En otra compilación no se activa.

## Conexión

- La lista de amigos es la de GummiNet. GummiHub deja sus nombres y cuentas de Steam en `.gummihub\friends.txt` y el mod la lee (`friends.lua`).
- Las invitaciones y la partida van de un juego al otro por los servidores de Steam (`native/net.cpp`). No hay que abrir puertos y ninguno ve la dirección del otro.
- El mod solo contesta a quien está en la lista.
- Quien invita es el anfitrión. Si se invitan los dos a la vez, lo es la cuenta con el número más bajo.
- Tras un corte, el anfitrión llama cada 3 segundos durante 2 minutos. Al volver, los dos se cuentan todo de nuevo.
- Los dos juegos comparan `PROTOCOL` (`session.lua`) al conectarse. Hay que subirlo cuando cambien los mensajes.

## El amigo en pantalla

- Es el Sora que el juego usa en las escenas, sin control ni colisiones, con su llave (`puppet.lua`).
- Unas 60 veces por segundo se envían posición, giro y animación por partes del cuerpo (`movement.lua`). Quien recibe muestra un pasado muy cercano para suavizar los saltos.
- Solo se ve si los dos están en el mismo mapa, y no durante las escenas.
- El nombre y la vida usan las letras y la barra del juego (`label.lua`). Se apagan con la distancia y desaparecen a 35 metros.
- Si pausa, espera de pie en el suelo aunque estuviera en el aire.
- Las atracciones se muestran con `rides.lua`. Las chispas de los golpes, las luces y lo que lleve en la mano, con `effects.lua`.

## Combate

- Cada enemigo lo mueve uno de los dos juegos y el otro lo copia (`foes.lua`). El que lo mueve decide su vida; el otro envía sus golpes.
- Un enemigo cambia de manos si está mucho más cerca del otro jugador. Si los dos están cerca, se reparten.
- El daño lo calcula el juego de quien pega. Cada uno recibe su experiencia.
- Las magias y disparos del amigo se ven, pero no hacen daño por su cuenta (`shots.lua`). Su cura alcanza a 6 metros.
- Quien cae o pausa cede sus enemigos al otro.
- Los platines, la vida y la magia que caen son los mismos en los dos juegos, y se los queda quien los recoge (`loot.lua`). Las cajas con materiales no: el juego no permite copiar lo que llevan dentro, así que cada uno tiene las suyas.
- Lo que rompe uno se rompe en los dos. Quien llega después lo encuentra ya roto.

## Historia

- El juego guarda la historia en marcas con nombre (`flags.lua`). Al conectarse se envían todas y vale la más avanzada (`story.lua`). Nadie retrocede.
- Si una marca da un premio y el juego no lo entrega solo, lo pide el mod.
- Si los dos están en el mismo mapa y uno entra en una escena, el otro es llevado allí. 
- Las escenas empiezan, se paran y acaban a la vez (`scenes.lua`). Quien va por delante espera con la pantalla «Esperando a…» (`waiting.lua`), que también sale mientras el otro carga o lee una ayuda. A los 3 segundos se puede seguir sin esperar.
- Para saltar una escena tienen que votarlo los dos, en la pausa del juego.
- Si uno cae y el otro gana el combate, al continuar vuelve con el combate ya ganado, junto a su amigo.
- No se puede viajar hasta el amigo hasta tener toda su historia: entrar en una zona sin la historia que le toca puede dejar la partida bloqueada.
- Las zonas a las que se puede viajar están en `guide.lua`. Faltan `dw_01`, `bt_07`, `rg_01`, `rg_03`, `ca_01` y `ew_01`, porque el juego se cierra o se congela al abrirlas directamente.

## Partidas

- El juego lee y guarda en `Documentos\My Games\KINGDOM HEARTS III\GummiMulti\together`. La primera vez es una copia de las partidas de siempre (`native/apart.h` y `native/saves.h`).
- El cambio de carpeta se hace al abrir el juego. Si falla, no se comparte la historia.
- En cada arranque se hace una copia con la fecha. Quedan las cinco últimas.

## Menús

- «Jugar con amigos» ocupa un botón libre del menú inicial y abre el submenú de «Especial» con otro contenido (`title_menu.lua`).
- «Multijugador» ocupa un botón libre del menú de pausa y usa la pantalla de Ayuda (`pause_menu.lua` y `together.lua`).
- En combate el juego solo muestra su pausa sencilla, sin la sección.
- El aguante de los enemigos se consigue devolviéndoles parte de cada golpe, porque el juego no permite superar su vida máxima.

## Al cambiar el código

- No usar `LoopAsync`: ejecuta el script en otro hilo y acaba cerrando el juego. Usar `LoopInGameThreadWithDelay`, o `LoopInGameThreadAfterFrames` para algo de cada fotograma.
- Comprobar `IsValid()` en cada paso. Pedir algo a un objeto vacío cierra el juego y `pcall` no lo evita.
- Comprobar con `loader.lua` que una clase está cargada del todo antes de crear algo con ella.
- No alargar las listas del juego. Solo se puede usar el espacio ya reservado.

## Límites

- El daño viaja como número, sin elemento ni efecto.
- El amigo no ve el cambio de color de la ropa en las transformaciones.
- No se puede levantar a quien ha caído.
- La nave gumi, los minijuegos y los cofres no se comparten.
- Queda por confirmar entre dos cuentas de Steam, y con la mayoría de los jefes de la historia.
