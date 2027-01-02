# Contribuir a Morphglass

[Read in English](CONTRIBUTING.md)

Gracias por ayudar. Una sola persona mantiene Morphglass y lee cada issue y cada pull request, así que esta página pide lo que hace rápida la revisión. Podés escribir en **español o en inglés**.

Nada de esto es estable hasta la versión 1.0.0: una parte sobre la que construyas todavía puede cambiar.

## Antes de empezar

- **Un error:** abrí un issue con la versión, la plataforma y el dispositivo, los pasos, y una imagen o un video corto si se ve.
- **Una corrección chica:** mandá el pull request directamente.
- **Un componente nuevo, un cambio en la API pública o una dependencia nueva:** abrí primero un issue y esperá la respuesta, para que nadie trabaje en algo que no va a entrar.

Un pull request puede rechazarse aunque esté bien hecho, si no va hacia donde va el proyecto.

## Qué necesita un cambio

- **Se ve y se mueve como lo de Apple.** Decí con qué lo comparaste (el sistema, su versión y el dispositivo) y adjuntá las dos imágenes, o las dos grabaciones si se mueve. Si Apple no tiene nada parecido, decilo.
- **Funciona fuera de tu computadora.** El código compartido es C++20 sin nada propio de un sistema. Lo que una plataforma no puede hacer necesita una alternativa. Decí en qué plataformas lo ejecutaste; GitHub compila las seis para un pull request.
- **Usa lo que ya está.** Buscá una vista, una animación o una función que exista antes de escribir otra.
- **Tiene un test** cuando cambia un comportamiento. Un componente nuevo también tiene una página en KitGallery y su línea en el [Roadmap](Documentation/Roadmap.md).
- **Trata de una sola cosa.** Dejá las otras correcciones y refactors para otro pull request.

Dale formato al C++ con el `.clang-format` del repositorio. En Linux, esto compila todo y corre los tests; el [README](README.md#platform-hosts-and-kitgallery) tiene los paquetes y las otras plataformas:

```sh
cmake -G Ninja -S . -B .build/linux -DCMAKE_BUILD_TYPE=Release -DMORPHGLASS_BUILD_SDL=ON
cmake --build .build/linux
ctest --test-dir .build/linux --output-on-failure
```

El dibujo en sí es del motor, [Lightmorph](https://github.com/Niiihuel/Lightmorph), que tiene su propio repositorio.

## Qué no puede entrar

- **Nada de Apple:** SF Symbols, fuentes, imágenes, sonidos, ni código sacado de sus sistemas. Medí lo que se ve en la pantalla, y escribí y dibujá lo tuyo.
- **Código que no podés compartir,** o con una licencia que no sea compatible con [MIT](LICENSE). Lo que aportás se publica con esa licencia.
- **Imágenes, íconos, video o audio hechos por una IA.**

## Uso de IA

Las herramientas de IA son bienvenidas, y Morphglass mismo está escrito con mucha ayuda de ellas. Lo que importa es que una persona entienda el trabajo y responda por él.

1. **Lo manda una persona.** Los agentes no pueden abrir issues ni pull requests, ni comentar, por su cuenta.
2. **Lo entendés.** Leé, ejecutá y revisá todo antes de pedirle a otra persona que lo haga. Si no podés explicar por qué funciona un cambio, y qué más toca, sin preguntarle a la herramienta, no está listo.
3. **Lo decís.** Nombrá la herramienta en el pull request, y qué hizo: «Claude Code escribió los tests», por ejemplo. Completar una línea o corregir un error de tipeo no cuenta.
4. **A las personas les escribís vos.** Los issues, las descripciones y las respuestas van con tus palabras. Si un pedazo de la respuesta de una herramienta ayuda, citalo, decí de dónde sale y agregá qué sacás de ahí. Traducir está bien: si no escribís inglés ni español, poné tu texto original debajo de la traducción.
5. **Afirmás solo lo que comprobaste.** «Probado en Android» quiere decir que lo ejecutaste ahí. Los resultados, los números y las imágenes salen de ejecuciones reales.

Un pull request que ignore esto, o que lleve más tiempo de revisión del que vale, puede cerrarse con un enlace a esta página. Podés volver con uno más chico. A quien los siga mandando se lo bloquea.

Estas reglas son para el trabajo que mandan otros. El responsable también usa herramientas de IA, y responde por el resultado.

Están adaptadas de las políticas de [Ghostty](https://github.com/ghostty-org/ghostty/blob/main/AI_POLICY.md), [LLVM](https://llvm.org/docs/AIToolPolicy.html) y [Zed](https://github.com/zed-industries/zed/blob/main/CONTRIBUTING.md#ai-policy).
