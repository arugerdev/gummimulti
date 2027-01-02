![GummiMulti](docs/media/banner.webp)

# GummiMulti

[English](README.en.md) · [Descargar](https://github.com/arugerdev/gummimulti/releases/latest) · [Cambios](CHANGELOG.md)

Mod para jugar la campaña de Kingdom Hearts III con un amigo, cada uno en su casa. Es el mod multijugador oficial de [GummiHub](https://github.com/arugerdev/gummihub).

![Los dos jugadores contra los mismos enemigos](docs/media/clip-combate.webp)

[Vídeo del mod en marcha](docs/media/gummimulti.mp4) (51 segundos, sin sonido)

## Instalar

Los dos necesitáis Kingdom Hearts III en Steam, [GummiHub](https://github.com/arugerdev/gummihub/releases/latest) 0.1.2 o posterior, la misma versión del mod y ser amigos en GummiNet.

1. Busca GummiMulti en la comunidad de GummiHub e instálalo.
2. Abre el juego desde GummiHub.

No hay que abrir puertos. Para quitarlo, desactívalo en GummiHub.

## Jugar

1. En el menú inicial, entra en **Jugar con amigos** y elige a tu amigo.
2. Tu amigo acepta la invitación en ese mismo menú.
3. Cargad cada uno vuestra partida. Os veréis al estar en la misma zona.

Durante la partida, la sección **Multijugador** del menú de pausa sirve para invitar, viajar junto a tu amigo, intercambiar objetos, cambiar los ajustes y desconectar. No aparece en mitad de un combate.

![La sección Multijugador del menú de pausa](docs/media/clip-menu.webp)

## Kingdom Hearts (el primero)

También hay un GummiMulti para Kingdom Hearts Final Mix, de la colección HD 1.5+2.5 ReMIX de Steam. Es un mod aparte: [descargar](https://github.com/arugerdev/gummimulti/releases?q=kh1) · [cambios](kh1/CHANGELOG.md) · [instrucciones](kh1/pack/LEEME.txt).

Tu amigo es otro Sora dentro de tu grupo, y compartís la historia, los enemigos, los cofres, la nave gumi y las copas del Coliseo. Se juega con amigos de Steam, desde **Partida en red** en el título o **Multijugador** en el menú.

El resto de esta página trata del mod de Kingdom Hearts III.

## Qué se comparte

- Los enemigos y su vida.
- La historia, sus recompensas y las escenas, si estáis en la misma zona. Se saltan por votación.
- Los platines y orbes que caen, y lo que se rompe.
- El aspecto de cada uno: ropa, llave espada, magias, transformaciones y atracciones.
- Platines, objetos y llaves espada, mediante intercambios.

Los cofres, la nave gumi y los minijuegos van por separado.

## Antes de empezar

- Tus partidas no se tocan. El mod usa una copia, en `Documentos\My Games\KINGDOM HEARTS III\GummiMulti`.
- Es para dos jugadores.
- Si uno cae, el otro sigue peleando. Con «Continuar» se vuelve a la partida.
- Si se corta la conexión, el mod intenta recuperarla durante dos minutos.
- A algunas zonas no se puede viajar desde el menú y hay que llegar jugando.

## Normas

- Respeta a la otra persona y no le estropees la partida ni la historia.
- Usa una copia legal del juego.
- No subas aquí archivos del juego ni datos de otras personas.
- Si algo falla, abre un [issue](https://github.com/arugerdev/gummimulti/issues) con la versión, la zona, quién invitó y qué estabais haciendo.

## Compilar

En Windows, con Rust y g++ (MinGW-w64):

```powershell
cargo install gummiforge --git https://github.com/arugerdev/gummihub --tag v0.1.2 --locked
.\build.ps1
```

El mod queda en `build\` y se añade en GummiHub, en **Mis mods**. El funcionamiento interno está explicado en [docs/funcionamiento.md](docs/funcionamiento.md).

El de Kingdom Hearts se compila con `.\kh1\build.ps1` y solo necesita g++. Su número está en `kh1/pack/gummihub.json` y sus cambios en `kh1/CHANGELOG.md`.

Para publicar una versión, cambia el número en `mod/gummihub.json`, añade su apartado en `CHANGELOG.md` y súbelo a `main`. GitHub crea la release.

## Licencia

[GPL-3.0](LICENSE). Una versión modificada no puede presentarse como oficial de GummiHub.

Proyecto de aficionados, sin relación con Square Enix ni Disney. Kingdom Hearts y sus personajes pertenecen a sus dueños.
