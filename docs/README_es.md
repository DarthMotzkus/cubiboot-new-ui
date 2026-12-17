<div align="center">

# cubiboot-new-ui

**Un reemplazo del IPL de GameCube que arranca tus juegos desde una cuadrícula de banners.**

<img width="320" height="240" alt="menú de cubiboot" src="https://github.com/user-attachments/assets/eb1d6fc9-f0eb-4a38-8f93-20daa4a0af19" />

Un fork de [makeo/cubiboot](https://github.com/makeo/cubiboot) — que a su vez es un fork de
[cubeboot](https://github.com/OffBroadway/cubeboot) de [TeamOffBroadway](https://github.com/OffBroadway) —
con soporte para SD2SP2, SD Gecko, GC Loader, Cube ODE, FlippyDrive y adaptadores SD similares.

[English](../README.md) · **Español**

</div>

---

> [!NOTE]
> La documentación en inglés fue reestructurada: el [README](../README.md) ahora es una guía
> rápida, con la instalación completa en [docs/INSTALL.md](INSTALL.md) y todas las opciones
> del `config.ini` en [docs/settings.md](settings.md). Esta página en español todavía sigue
> la estructura anterior y puede estar desactualizada — ante cualquier diferencia, vale la
> versión en inglés.

---

## Contenido

- [Novedades de este fork](#novedades-de-este-fork)
- [Antes de empezar](#antes-de-empezar)
- [Descargas](#descargas)
- [Instalación](#instalación)
  - [Método 1: PicoBoot o PicoLoader con gekkoboot](#método-1-picoboot-o-picoloader-con-gekkoboot)
  - [Método 2: PicoLoader con cubiboot integrado](#método-2-picoloader-con-cubiboot-integrado)
  - [Método 3: GC Loader o Cube ODE](#método-3-gc-loader-o-cube-ode)
  - [Método 4: FlippyDrive](#método-4-flippydrive)
  - [Reinicio en el juego](#reinicio-en-el-juego)
- [Actualizar](#actualizar)
- [Configuración](#configuración)
  - [Todas las opciones](#todas-las-opciones)
  - [Diseño del menú](#diseño-del-menú)
  - [Carpeta de inicio](#carpeta-de-inicio)
  - [Recordar el último jugado](#recordar-el-último-jugado)
  - [Apps homebrew](#apps-homebrew)
  - [De dónde se leen los juegos](#de-dónde-se-leen-los-juegos)
  - [Iniciar Swiss desde el menú](#iniciar-swiss-desde-el-menú)
  - [Colores](#colores)
  - [Logo de arranque personalizado](#logo-de-arranque-personalizado)
- [Carpetas grandes y el pool de banners](#carpetas-grandes-y-el-pool-de-banners)
- [Limitaciones conocidas](#limitaciones-conocidas)
- [Compilación](#compilación)
- [Créditos](#créditos)

---

## Novedades de este fork

Lo que este fork añade sobre [makeo/cubiboot](https://github.com/makeo/cubiboot):

| | |
|---|---|
| **Menú en cuadrícula con banners** | Portado desde cubeboot. Tres diseños, seleccionables con [`menu_grid_type`](#diseño-del-menú); usa `small_banners` por defecto incluso sin `config.ini`. |
| **Nombres de archivo reales** | La lista muestra el **nombre del archivo** `.iso` en lugar del nombre interno del juego, y carga el banner correcto de cada disco en juegos multidisco (por ejemplo Resident Evil 0 Disco 1 / Disco 2). |
| **Apps homebrew con banner** | Una carpeta con `default.dol` junto a `opening.bnr` aparece como una aplicación lanzable con su propio banner, en vez de una carpeta que hay que abrir. Mira [Apps homebrew](#apps-homebrew). |
| **Recordar el último jugado** | [`remember_last_game = on`](#recordar-el-último-jugado) abre el menú en la carpeta del último juego o app que arrancaste, ya resaltado — pulsas **A** y listo. |
| **Juegos desde la SD del ODE / FlippyDrive** | [`device_order`](#de-dónde-se-leen-los-juegos) puede apuntar cubiboot a la tarjeta SD que está dentro de un GC Loader, de una Cube ODE o de una FlippyDrive, así el menú lista lo que ya hay en ella sin un segundo lector. |
| **Arreglo de banners en arranque en frío** | Los pools de banners viven en memoria baja que PicoBoot no limpia en arranque en frío, así que flags de "en uso" obsoletos solapaban búferes (corrupción) o los dejaban sin ninguno (en blanco) — peor cuanto más fría la consola. Ahora los pools se ponen a cero al inicio y los banners quedan residentes en MRAM. |
| **Juegos desde una memory card MMCE** | Un [FlipperMCE](https://github.com/FlipperMCE/firmware) (u otro dispositivo MMCE) en una ranura de memory card también es un almacenamiento: [`device_order`](#de-dónde-se-leen-los-juegos) lo llama `mmce_b` / `mmce_a`, y el menú lee su microSD mientras el dispositivo sigue sirviendo la memory card. |
| **Nombre de la carpeta en el encabezado** | El encabezado del menú nombra la carpeta que estás navegando; en la raíz de la tarjeta muestra el nombre de tu dispositivo (por ejemplo SD2SP2, ODE SD, FLIPPY SD, SLOT A/B SD, MMCE A/B SD). |
| **Texto que se desplaza** | Un título más largo que el cuadro de info [se desplaza solo](#todas-las-opciones); la descripción se desplaza con **L**/**R**. |
| **Menú panorámico 16:9** | [`force_widescreen = on`](#todas-las-opciones) renderiza todo el menú anamórfico, así sale con las proporciones correctas en una TV puesta en Full/16:9. Portado de [cubeboot PR #57](https://github.com/OffBroadway/cubeboot/pull/57). |
| **Logo de arranque personalizado** | [`cube_logo`](#logo-de-arranque-personalizado) cambia el texto "GAMECUBE" de la animación de arranque por tu propia imagen. Dibújala donde quieras y convierte el PNG con el [conversor de logo](https://htmlpreview.github.io/?https://github.com/DarthMotzkus/cubiboot-new-ui/blob/main/tools/cube-logo-converter/index.html) — una página de navegador con vista previa, sin instalar nada. |
| **Marca Cubiboot** | El banner de Cubiboot en el loader y en la intro de la BIOS del `.iso`, reemplazando el "Game Play" de gc-linux. |

Lista completa de cambios frente al upstream: [docs/FORK_CHANGES.md](FORK_CHANGES.md).
Cómo encaja todo (en inglés): [docs/ARCHITECTURE.md](ARCHITECTURE.md).

## Antes de empezar

> [!IMPORTANT]
> - Formatea la tarjeta SD como **exFAT**, no FAT32. En FAT32 la carga es muy lenta.
> - Mantén los nombres de `.iso` y `.dol` por debajo de **28 caracteres**, o se recortan en la lista.
> - Ni `ipl.dol` ni `cubiboot.iso` funcionan en **Dolphin Emulator**, ni siquiera configurando un IPL.bin.

También necesitas [Swiss](https://github.com/emukidid/swiss-gc/releases/latest): cubiboot lo
encadena para arrancar los juegos. Renombra su `.dol` a **`swiss-gc.dol`** y ponlo en la
**raíz** de la tarjeta que cubiboot va a leer.

Estos archivos siempre van en la **raíz** de esa tarjeta:

```
/ipl.dol                        (solo para el método de instalación 1)
/config.ini
/swiss-gc.dol
/swiss/patches/apploader.img    (solo si quieres reinicio en el juego)
```

Tus juegos pueden estar donde quieras, incluso en subcarpetas — mira
[`default_folder`](#carpeta-de-inicio).

> [!NOTE]
> **En una FlippyDrive** las dos últimas líneas funcionan distinto. La unidad trae su propio
> Swiss en su **flash interna**, y cubiboot usa esa copia **primero** — el `swiss-gc.dol` de
> la tarjeta es solo una precaución por si la copia de la flash falta. Y `apploader.img` no
> se usa en absoluto: el reinicio en el juego en una FlippyDrive va por la opción **Reboot**
> de Swiss ([detalles](#reinicio-en-el-juego)). El `config.ini` también necesita
> `swiss_on_dvd_boot = off` ahí — mira el [Método 4](#método-4-flippydrive).

## Descargas

Cada release etiquetada (`v*`) publica:

| Archivo | Qué es |
|---------|--------|
| **`EXTRACT_TO_ROOT.zip`** | Todo lo que va en la tarjeta SD (`ipl.dol`, `config.ini`, `swiss/patches/apploader.img`). Extráelo en la raíz de la tarjeta — el punto de partida más fácil. |
| `ipl.dol` | El loader cubiboot (un reemplazo del IPL de GameCube). Se arranca vía PicoBoot/PicoLoader + gekkoboot. |
| `flippydrive.dol` | El loader para una **FlippyDrive** — el mismo binario que `ipl.dol`. **Renómbralo a `cubeboot.dol`** y flashéalo dentro de la unidad; mira el [Método 4](#método-4-flippydrive). Necesita firmware de FlippyDrive **1.4.6-pre-release o superior** — con firmware más antiguo los juegos no cargan. |
| `cubiboot_picoloader_payload.uf2` | Firmware de PicoLoader con cubiboot **integrado**, en un solo archivo — flashea solo este en la RP2040 Pico (nada que flashear antes); no hace falta ningún archivo del loader en la tarjeta. Arranca con **una sola** animación: la de fábrica queda parcheada (mantén **A** al encender para verla). |
| `cubiboot.iso` | Imagen de disco GameCube arrancable para **GC Loader** y **Cube ODE**, con la marca Cubiboot. Renómbrala a `boot.iso` para arrancar al encender. Arranca con **una sola** animación: la de fábrica queda parcheada (mantén **A** al encender para verla). |
| `apploader.img` | El redirector de **reinicio en el juego** de Swiss. Incrusta el loader de *esta* compilación, así la combinación de reinicio vuelve a este menú — por eso hay que reemplazarlo en cada [actualización](#actualizar). Va en `SD:/swiss/patches/`. No se usa en una **FlippyDrive**, que consigue el reinicio con la opción **Reboot** de Swiss. |
| `config.ini` | Configuración de ejemplo mínima (`menu_grid_type = small_banners`). Va en la raíz de la tarjeta. |

[**→ Última release**](https://github.com/DarthMotzkus/cubiboot-new-ui/releases/latest)

## Instalación

Elige el que corresponda a tu consola:

| Tu equipo | Usa |
|---|---|
| Modchip PicoBoot o PicoLoader | [Método 1](#método-1-picoboot-o-picoloader-con-gekkoboot) — recomendado, se actualiza cambiando archivos en la SD |
| PicoLoader, y no quieres archivos del loader en la tarjeta | [Método 2](#método-2-picoloader-con-cubiboot-integrado) |
| GC Loader o Cube ODE, sin modchip | [Método 3](#método-3-gc-loader-o-cube-ode) |
| FlippyDrive | [Método 4](#método-4-flippydrive) — la unidad arranca cubiboot por sí misma (firmware **1.4.6-pre-release** o superior) |

### Método 1: PicoBoot o PicoLoader con gekkoboot

**Recomendado.** Actualizar cubiboot después es solo reemplazar archivos en la tarjeta SD
— sin desarmar nada. Mira [Actualizar](#actualizar) para saber cuáles.

1. Flashea tu Pico con el `.uf2` del chip que realmente tienes — son placas distintas, no dos
   nombres para lo mismo: [PicoBoot](https://github.com/webhdx/PicoBoot) para una instalación
   PicoBoot, o [PicoLoader](https://github.com/makeo/PicoLoader) para una PicoLoader.
2. Descarga [`ipl.dol`](https://github.com/DarthMotzkus/cubiboot-new-ui/releases/latest/download/ipl.dol)
   y cópialo a la **raíz** de tu tarjeta SD.
3. Pon [Swiss](https://github.com/emukidid/swiss-gc/releases/latest) en la tarjeta como
   `swiss-gc.dol`, más un [`config.ini`](#configuración) y tus juegos.

### Método 2: PicoLoader con cubiboot integrado

Cubiboot vive en el firmware de la Pico, así que en la tarjeta solo hacen falta los juegos y
`swiss-gc.dol`.

1. (Recomendado) Si la Pico ya fue flasheada antes, límpiala primero: en modo BOOTSEL,
   copia [`universal_flash_nuke.uf2`](https://github.com/DarthMotzkus/cubiboot-new-ui/raw/main/tools/flash-nuke/universal_flash_nuke.uf2)
   para que restos de una instalación anterior no interfieran con la nueva.
2. Descarga [`cubiboot_picoloader_payload.uf2`](https://github.com/DarthMotzkus/cubiboot-new-ui/releases/latest/download/cubiboot_picoloader_payload.uf2)
   — ya incluye el firmware completo de [PicoLoader](https://github.com/makeo/PicoLoader)
   con cubiboot integrado como payload, así que no hay que flashear nada antes.
3. Mantén pulsado el botón de la RP2040 Pico mientras la conectas al PC.
4. Copia el `.uf2` a la unidad USB que aparece; la Pico se reinicia ejecutando cubiboot.
5. Pon Swiss en tu tarjeta SD2SP2 / SD Gecko como `swiss-gc.dol`, junto con un
   [`config.ini`](#configuración) y tus juegos.

> [!NOTE]
> PicoLoader arranca el payload a través de la IPL original (como un disco), lo que antes
> añadía la animación de fábrica delante de la de cubiboot — dos animaciones seguidas. El
> payload ahora parchea la animación de fábrica, así que lo esperado es **una sola**
> animación (la de cubiboot). Mantener **A** al encender muestra la animación de fábrica;
> en una revisión de IPL que el parche no conozca, siguen saliendo las dos — inofensivo,
> pero vale la pena reportarlo.

> [!WARNING]
> Con este método, cada actualización de cubiboot implica abrir la consola y volver a
> flashear la Pico. El método 1 es más cómodo de mantener.

### Método 3: GC Loader o Cube ODE

`cubiboot.iso` es una imagen de disco GameCube arrancable que sencillamente *es* el loader
cubiboot — sin modchip.

1. Descarga [`cubiboot.iso`](https://github.com/DarthMotzkus/cubiboot-new-ui/releases/latest/download/cubiboot.iso).
2. Ponlo en la tarjeta de tu [GC Loader](https://gcloaderhq.com/) (o de tu Cube ODE). El ODE
   no tiene menú propio: al encender monta como disco el **`boot.iso`** de la raíz de su
   tarjeta, y la consola lo arranca como cualquier disco de juego. Así que hay dos formas:
   - **Arrancar directo en cubiboot:** renombra el archivo a **`boot.iso`** y ponlo en la
     **raíz** de la tarjeta del ODE, en lugar del `boot.iso` que hubiera. La consola entra
     directo en el menú de cubiboot cada vez que la enciendes.
   - **Dejar Swiss como `boot.iso`:** deja Swiss donde está, copia `cubiboot.iso` en
     cualquier lugar de la tarjeta y ábrelo desde el explorador de archivos de Swiss cuando
     quieras usar cubiboot.
3. Elige de dónde salen los juegos:
   - **De la propia tarjeta SD del ODE** (sin segundo lector): pon `swiss-gc.dol` y un
     `config.ini` con `device_order = gcldr` en la **raíz de esa misma tarjeta**. Mira
     [De dónde se leen los juegos](#de-dónde-se-leen-los-juegos).
   - **De un adaptador SD** (SD2SP2 / SD Gecko): no hay nada que configurar — los lectores de
     tarjeta van primero por defecto. Prepara la tarjeta del adaptador como siempre.

> [!NOTE]
> El IPL de la propia consola siempre corre antes de que un GC Loader o una Cube ODE cargue un
> disco, así que antes se veía la animación de fábrica y luego la de cubiboot — dos animaciones
> seguidas. Desde la v1.13.0, las versiones traen un disco que quita la animación de
> fábrica, así que lo esperado es **una sola** animación (la de cubiboot). Mantener **A** al
> encender muestra la de fábrica.

> [!NOTE]
> Hasta la v1.12.4, cualquier juego o programa elegido en la cuadrícula terminaba en
> **pantalla negra** cuando los juegos estaban en la propia tarjeta del ODE
> (`device_order = ode`), aunque el menú funcionaba. Corregido en la v1.13.0: el loader ahora se
> asegura de que el programa recién leído de la tarjeta del ODE esté entero en memoria antes de
> arrancarlo. SD2SP2, SD Gecko y FlippyDrive nunca tuvieron el problema y siguen exactamente
> el mismo camino de siempre.

> [!NOTE]
> Una **Cube ODE** habla el mismo protocolo de unidad que un GC Loader y se instala igual.
> Swiss la muestra como "GC Loader compatible". En una Cube ODE, Swiss puede detenerse con
> **"Failed to read FST"** en un juego cuyo archivo está fragmentado en la tarjeta
> ([swiss-gc#954](https://github.com/emukidid/swiss-gc/issues/954)) — eso es entre Swiss y
> el dispositivo, no cubiboot. Copiar los juegos en una tarjeta recién formateada mantiene
> cada archivo en una sola pieza.

### Método 4: FlippyDrive

Una FlippyDrive arranca su propio loader desde su **flash interna**, así que cubiboot reemplaza
la entrada `cubeboot` que hay ahí. Los juegos, el `config.ini` y Swiss siguen en la tarjeta SD
como siempre.

La unidad lo carga **por su nombre**, así que tiene que acabar llamándose `cubeboot.dol`. Con
cualquier otro nombre es solo un archivo más dentro de la flash.

> [!IMPORTANT]
> **Actualiza primero el firmware de la FlippyDrive: cubiboot necesita 1.4.6-pre-release o
> superior.** Con firmware más antiguo el menú aparece pero **los juegos no cargan**. Las
> actualizaciones están en [flippydrive.com/updates](https://flippydrive.com/updates) — y como
> actualizar el firmware restaura el `cubeboot` original, hazlo **antes** de flashear
> cubiboot, no después. El firmware también trae un **build antiguo de Swiss** en su flash —
> aprovecha y reemplázalo por el [último Swiss](https://github.com/emukidid/swiss-gc/releases/latest),
> igual que `cubeboot.dol` en los pasos 3–8 (con el nombre `swiss-gc.dol`).

**Pon el archivo en la tarjeta SD de la unidad:**

1. Descarga [`flippydrive.dol`](https://github.com/DarthMotzkus/cubiboot-new-ui/releases/latest/download/flippydrive.dol)
   y **renómbralo a `cubeboot.dol`**. Es el mismo loader que `ipl.dol`; solo cambia el nombre
   que la unidad exige.
2. Cópialo a la **raíz de la tarjeta SD de la FlippyDrive**.

**Escríbelo en la flash de la unidad, usando Swiss:**

3. Enciende **manteniendo X** para entrar al [menú del bootloader](https://docs.flippydrive.com/bootloader.html)
   de la unidad.
4. Elige **Boot Onboard DOL** → **swiss-gc**. (Swiss viene en la flash de la unidad, así que
   esto funciona incluso antes de poner Swiss en la tarjeta.)
5. En Swiss, activa **Enable File Management** en los ajustes si no lo está ya — sin eso, el
   menú del paso 7 no aparece.
6. Navega hasta `cubeboot.dol` en la tarjeta SD y resáltalo.
7. Pulsa **Z** para abrir *Manage File*, y luego **X** para *Copy*.
8. Elige **FlippyDrive Flash** como dispositivo de destino, y su raíz como carpeta de destino.
   Confirma sobrescribir el `cubeboot.dol` que ya está ahí.
9. Reinicia. La unidad lo carga automáticamente y llegas al menú de cubiboot.
10. Pon un [`config.ini`](#configuración) y tus juegos en la tarjeta SD, y asegúrate de que
    tenga `swiss_on_dvd_boot = off` — el arranque de discos a través de Swiss no funciona en
    una FlippyDrive, y con la opción activada (el valor por defecto) un disco físico arranca
    a una pantalla negra. El `swiss-gc.dol` en la tarjeta es **opcional** aquí: cubiboot
    arranca los juegos con el Swiss que ya está en la **flash** de la unidad, y solo recurre
    a un `swiss-gc.dol` en la raíz de la tarjeta si la copia de la flash falta. Dejar uno de
    todas formas es una precaución barata.

> [!IMPORTANT]
> El paso 3 es lo que hace posible el paso 8, y es el que la gente se salta. Arrancar
> normalmente deja al loader de la unidad **con la copia de `cubeboot.dol` de la flash
> abierta**, y un archivo abierto no se puede sobrescribir: la copia falla, a veces sin un
> error claro. Mantener X entrega el control sin que ese archivo llegue a abrirse.

> [!WARNING]
> **Actualizar el firmware de la FlippyDrive restaura el `cubeboot` original**, así que
> cubiboot desaparece y hay que repetir esto. La documentación de la propia unidad lo dice
> claro: *"any custom DOL files might get erased during the firmware update process."* No se
> pierde nada de la tarjeta SD — solo la copia que está dentro de la unidad.

**Swiss y el reinicio en el juego** son más simples en una FlippyDrive que en cualquier otro
sitio. Swiss sale de la **flash** de la unidad — cubiboot prefiere esa copia, y un
`swiss-gc.dol` en la raíz de la tarjeta es solo el respaldo. Y el reinicio en el juego no
necesita **ningún `apploader.img`**: la unidad carga cubiboot desde su flash en cada
reinicio, así que un reinicio normal ya vuelve al menú. Pon el **In-Game Reset** de Swiss en
**`Reboot`** (Settings → Global Game Settings) — cubiboot lo pasa automáticamente para los
juegos que arranca él, así que ese ajuste solo importa para juegos que inicies desde el
propio Swiss.

**Los discos físicos son la excepción**: en una FlippyDrive arrancan de forma nativa, no a
través de Swiss. Mantén [`swiss_on_dvd_boot = off`](#iniciar-swiss-desde-el-menú) en el
`config.ini` — con la opción activada, pulsar START sobre un disco acaba en una pantalla
negra, porque Swiss se niega a tomar el control del lector óptico mientras hay una
FlippyDrive presente. El arranque nativo sigue siendo libre de región.

> [!NOTE]
> El menú del bootloader de la unidad también tiene una entrada **`remote`** que la sirve por
> FTP/SMB. Si llega a la flash, es una forma más fácil de dejar el archivo ahí que los pasos
> 5–8. No hemos verificado qué expone, así que la ruta por Swiss de arriba es la documentada.

### Reinicio en el juego

Opcional, funciona con todos los métodos anteriores. La combinación es **Z + A + START**
dentro de un juego, y vuelve al menú de cubiboot. Cómo llega ahí depende del hardware:

**FlippyDrive ([Método 4](#método-4-flippydrive)): nada que instalar.** La unidad carga
cubiboot desde su flash en cada reinicio, así que un reinicio normal ya cae en el menú —
cubiboot le indica a Swiss el reinicio tipo **Reboot** automáticamente para cada juego que
arranca. Sin `apploader.img` en ningún sitio. (Si además inicias juegos desde el propio
Swiss, pon su **In-Game Reset** en **`Reboot`** en **Settings → Global Game Settings** para
que esos también lo tengan. La opción `Apploader` **no** funciona en una FlippyDrive.)

**Todo lo demás (Métodos 1–3):**

1. Descarga [`EXTRACT_TO_ROOT.zip`](https://github.com/DarthMotzkus/cubiboot-new-ui/releases/latest/download/EXTRACT_TO_ROOT.zip).
2. Extráelo en la **raíz** de la tarjeta SD — esto deja `apploader.img` dentro de
   `swiss/patches/`.
3. En Swiss, entra a **Settings → Global Game Settings (4/6)** y pon **In-Game Reset** en
   **`Apploader`**, luego *Save & Exit*.
4. Pulsa **Z + A + START** dentro de un juego para volver al menú de cubiboot.

## Actualizar

> [!IMPORTANT]
> `apploader.img` lleva su propia copia completa del loader — así es como la combinación de
> reinicio devuelve el control sin arrancar en frío. Por eso, si configuraste el reinicio en
> el juego, **hay que reemplazar `apploader.img` en cada actualización, junto con el loader
> mismo.** Si reemplazas solo uno de los dos, la consola queda con dos versiones distintas de
> cubiboot.

Nada te avisa cuando se desincronizan, y eso es lo que hace que valga la pena saberlo: el
arranque en frío entra al menú nuevo y el reinicio en el juego entra al viejo. El síntoma es
un arreglo o una opción nueva que funciona bien hasta que reinicias desde un juego.

Si nunca instalaste `apploader.img`, no hay nada que mantener sincronizado — reemplaza el
loader y listo. Una **FlippyDrive** nunca tiene uno: su reinicio en el juego es un reinicio
normal, así que en ese hardware lo único que se reemplaza es el loader en la flash de la
unidad.

| Instalado con | Reemplaza |
|---|---|
| [Método 1](#método-1-picoboot-o-picoloader-con-gekkoboot) | `ipl.dol` **y** `swiss/patches/apploader.img` |
| [Método 2](#método-2-picoloader-con-cubiboot-integrado) | vuelve a flashear `cubiboot_picoloader_payload.uf2` **y** reemplaza `swiss/patches/apploader.img` en la tarjeta |
| [Método 3](#método-3-gc-loader-o-cube-ode) | `cubiboot.iso` **y** `swiss/patches/apploader.img` |
| [Método 4](#método-4-flippydrive) | vuelve a flashear el loader **dentro de la unidad** (pasos más abajo) — sin `apploader.img` |

Los dos archivos salen de la misma release — mezclar un `apploader.img` de una release con un
loader de otra es exactamente la situación de la que habla esta sección.

### Actualizar una FlippyDrive

El loader vive dentro de la unidad, así que no hay ningún archivo en la tarjeta que cambiar: el
nuevo tiene que escribirse sobre la copia de la flash, igual que llegó ahí:

1. Descarga [`flippydrive.dol`](https://github.com/DarthMotzkus/cubiboot-new-ui/releases/latest/download/flippydrive.dol),
   **renómbralo a `cubeboot.dol`** y cópialo a la raíz de la tarjeta SD de la unidad,
   reemplazando el anterior si lo hay.
2. Enciende **manteniendo X** → **Boot Onboard DOL** → **swiss-gc**.
3. En Swiss, resalta `cubeboot.dol` en la tarjeta SD, pulsa **Z** para *Manage File* y luego
   **X** para *Copy*.
4. Dispositivo de destino **FlippyDrive Flash**, carpeta de destino su raíz; confirma la
   sobrescritura.
5. Reinicia — la unidad carga el nuevo automáticamente.

El detalle completo, incluido el ajuste de Swiss que hay que activar antes, está en el
[Método 4](#método-4-flippydrive).

> [!IMPORTANT]
> Mantener X en el paso 2 es lo que hace posible el paso 4. Si arrancas normalmente, el loader
> de la unidad ya tiene **la copia de la flash abierta**, así que la sobrescritura se rechaza:
> la actualización parece funcionar y sigue arrancando la versión vieja. Si una release nueva
> no cambia nada en una FlippyDrive, esta es la razón.

También conviene saber: actualizar el **firmware de la propia FlippyDrive** restaura el
`cubeboot` original y borra cubiboot de la flash, así que repite los pasos de arriba después.
Tu `config.ini`, tus juegos y `swiss-gc.dol` en la tarjeta SD no se tocan en ningún momento.

Volver a extraer [`EXTRACT_TO_ROOT.zip`](https://github.com/DarthMotzkus/cubiboot-new-ui/releases/latest/download/EXTRACT_TO_ROOT.zip)
resuelve los dos de una vez en el Método 1, pero también trae `config.ini` y sobrescribirá el
tuyo — copia el tuyo aparte primero, o saca del zip solo esos dos archivos.

Para comprobar qué está instalado, las dos líneas bajo el logotipo de Cubiboot en el menú
indican la versión. El arranque en frío y el reinicio en el juego deben mostrar la misma.

## Configuración

Pon un `config.ini` en la raíz de la tarjeta que cubiboot lee. Es opcional: sin él obtienes
el diseño `small_banners` y la raíz de la tarjeta como carpeta de inicio.

Las releases incluyen una plantilla comentada con todas las opciones — es
[`.ci/config.ini`](../.ci/config.ini) en este repositorio, y `config.ini` en el zip de la
release. El bloque de abajo es la versión corta.

```ini
[cubeboot]

; Diseño de la cuadrícula del menú de selección:
;   small_banners = banners pequeños, 4 columnas  (por defecto)
;   banners       = banners grandes, 3 columnas
;   square_icons  = iconos cuadrados, 8 columnas
menu_grid_type = small_banners

; Un solo color para toda la interfaz -- logo de arranque, cubos del menú, la caja de info
; al pie de la lista de juegos y el PRESS START grande (hex, ejemplo naranja):
; theme_color = ff9801

; Color solo del logo del cubo en el arranque (hex, tiene prioridad sobre theme_color):
; cube_color = ff9801

; Carpeta en la que se abre el menú al arrancar. Coméntala para la raíz de la tarjeta.
; default_folder = /games

; Preseleccionar el último juego o app arrancado al abrir el menú (on / off).
remember_last_game = off

; De qué almacenamiento leer los juegos, el preferido primero: sd2sp2, slot_b, slot_a,
; mmce_b, mmce_a (FlipperMCE), ode (GC Loader / Cube ODE) y flippy (FlippyDrive). Los
; nombres de volumen de FatFs (sdc, sdb, sda, mcpb, mcpa, gcldr, fldrv) también funcionan.
; Deja comentado para usar el valor por defecto.
; device_order = sd2sp2, slot_b, slot_a, mmce_b, mmce_a, ode, flippy
```

### Todas las opciones

| Clave | Valores | Por defecto | Qué hace |
|-------|---------|-------------|----------|
| [`menu_grid_type`](#diseño-del-menú) | `small_banners` · `banners` · `square_icons` | `small_banners` | Diseño de la cuadrícula |
| [`default_folder`](#carpeta-de-inicio) | ruta | raíz de la tarjeta | Carpeta en la que abre el menú |
| [`remember_last_game`](#recordar-el-último-jugado) | `on` · `off` | `off` | Preselecciona el último juego arrancado |
| `text_scroll` | `on` · `off` · segundos | `on` | Desplaza solo un título que no cabe en el cuadro de info |
| `big_titles_scroll_speed` | `1`-`255` | `10` | Fotogramas por carácter del desplazamiento del título |
| [`device_order`](#de-dónde-se-leen-los-juegos) | nombres de dispositivo | `sd2sp2, slot_b, slot_a, mmce_b, mmce_a, ode, flippy` | De qué almacenamiento leer los juegos |
| [`theme_color`](#colores) | RGB hex · `random` | original | Un color para toda la interfaz |
| [`cube_color`](#colores) | RGB hex · `random` | `theme_color` | Color del logo de arranque |
| [`menu_cube_color`](#colores) | RGB hex · `random` · nombre de paleta | `theme_color` | Cubos / banners de la cuadrícula |
| [`menu_box_color`](#colores) | RGB hex · `random` | `theme_color` | Panel de info bajo la lista de juegos |
| [`menu_start_color`](#colores) | RGB hex · `random` | `theme_color` | El "PRESS START" grande de bloques |
| `preboot_delay_ms` | milisegundos | `0` | Espera antes de la animación de arranque, para que la TV sincronice |
| `postboot_delay_ms` | milisegundos | `0` | Mantiene el último fotograma tras elegir un juego, antes de arrancarlo |
| [`cube_logo`](#logo-de-arranque-personalizado) | ruta a un `.raw` | texto original | Tu imagen en lugar del texto "GAMECUBE" del arranque |
| [`swiss_on_dvd_boot`](#iniciar-swiss-desde-el-menú) | `on` · `off` | `on` | Si un disco físico arranca a través de Swiss (lo que mantiene el IGR). **Debe estar `off` en una FlippyDrive** — ahí el arranque de discos vía Swiss no funciona |
| `force_widescreen` | `on` · `off` | `off` | Menú anamórfico para una TV en 16:9 |
| `force_progressive` | `on` · `off` | `off` | Renderiza el menú en 480p (escaneo progresivo) |

Esa es la lista completa. Referencia completa: [docs/settings.md](settings.md).

### Diseño del menú

| Valor | Diseño |
|-------|--------|
| `small_banners` | banners pequeños, 4 columnas (**por defecto**) |
| `banners` | banners grandes, 3 columnas |
| `square_icons` | iconos cuadrados, 8 columnas |

`square_icons` es el que conviene para carpetas muy grandes — mira
[Carpetas grandes y el pool de banners](#carpetas-grandes-y-el-pool-de-banners).

### Carpeta de inicio

`default_folder` define el directorio en el que abre el menú. Déjala sin definir (o
comentada) para abrir en la raíz de la tarjeta. Se añade una `/` inicial automáticamente si
la omites, y si la carpeta no se puede abrir cubiboot vuelve a la raíz.

> [!NOTE]
> `default_folder` solo cambia dónde busca el menú **juegos y homebrew**
> (`.dol` / `.dol.gz` / `.iso` / …). Los archivos de sistema siguen teniendo que estar en la
> raíz de la tarjeta: `ipl.dol`, `config.ini`, `swiss-gc.dol` y `swiss/patches/apploader.img`.

### Recordar el último jugado

`remember_last_game = on` hace que el menú abra **en la carpeta del último juego o app que
arrancaste**, con ese juego ya resaltado — así en el siguiente arranque solo pulsas **A**.
Desactivado por defecto.

> [!IMPORTANT]
> Esto lee la lista de recientes de Swiss, así que Swiss tiene que estar manteniéndola. En
> Swiss, abre **Settings** y pon **Recent List** en **On** (escribe `RecentListLevel=On` en
> `/swiss/settings/global.ini`). Si está en **Off** no hay ningún `recent.ini` que leer y
> cubiboot recae en [`default_folder`](#carpeta-de-inicio).

<details>
<summary><b>Cómo funciona, y cómo interactúa con <code>default_folder</code></b></summary>

<br/>

- Cubiboot arranca los juegos encadenando **Swiss** con autoload, así que Swiss registra cada
  lanzamiento en su propia lista de recientes (`/swiss/settings/recent.ini`). Cubiboot solo
  **lee** esa lista — no hay ningún archivo extra que escribir.
- En el siguiente arranque en frío el menú abre directamente en la carpeta que contiene el
  juego más reciente — incluida una subcarpeta por letra o género, no solo `default_folder` —
  y lo resalta. Navega normalmente (**B** sube un nivel).
- **Sin bloqueos:** para esa primera carpeta cubiboot *no* espera a todos los banners antes de
  mostrar la lista. Escanea la carpeta (rápido — solo cabeceras), pone el cursor sobre tu
  último juego y un **hilo en segundo plano** rellena los banners por prioridad: primero la
  ventana visible alrededor de tu juego, para que aparezca casi al instante sin importar el
  tamaño de la carpeta, y luego el resto mientras el menú ya se puede usar. Pulsar **A**
  funciona aunque los banners aún se estén cargando.

**`remember_last_game` tiene prioridad sobre `default_folder`.** Con esta opción activada el
menú **siempre** abre en la carpeta del último juego. `default_folder` (o la raíz de la
tarjeta, si no está definida) solo se usa como respaldo: en el primer arranque antes de haber
jugado a nada, o si la carpeta del último juego ya no existe.

**Carpetas grandes:** si la carpeta del último juego tiene más juegos de los que caben en el
pool de banners (>128), pasa a la ventana deslizante — los banners se leen de la tarjeta a
medida que aparecen. En cualquier caso tu juego resaltado se muestra primero. Mira
[Carpetas grandes y el pool de banners](#carpetas-grandes-y-el-pool-de-banners).

</details>

### De dónde se leen los juegos

`device_order` lista el almacenamiento que cubiboot debe usar, el preferido primero. La
primera entrada que monte se convierte en el volumen del que sale todo: el volcado del IPL,
`swiss-gc.dol`, los banners y los juegos que el menú lista.

| Nombre | Dónde está |
|--------|------------|
| `sd2sp2` (o `sdc`) | Puerto serie 2 — un **SD2SP2** |
| `slot_b` (o `sdb`) | **Ranura B** de memory card — un SD Gecko |
| `slot_a` (o `sda`) | **Ranura A** de memory card — un SD Gecko |
| `mmce_b` (o `mcpb`) | **Ranura B** de memory card — la microSD de un dispositivo MMCE, p. ej. un [FlipperMCE](https://github.com/FlipperMCE/firmware) |
| `mmce_a` (o `mcpa`) | **Ranura A** de memory card — la microSD de un dispositivo MMCE |
| `ode` (o `gcloader`, `gcldr`) | La tarjeta SD **dentro de un ODE** — un [GC Loader](https://gcloaderhq.com/) o una Cube ODE |
| `flippy`, `flippydrive` (o `fldrv`) | La tarjeta SD **dentro de una FlippyDrive** — no es un ODE: va en el cable de la unidad óptica, al lado de ella, en vez de reemplazarla |

El valor por defecto, cuando la clave no está:

```ini
device_order = sd2sp2, slot_b, slot_a, mmce_b, mmce_a, ode, flippy
```

Dejar un dispositivo fuera de la lista es como mantienes a cubiboot lejos de él — no hay un
interruptor de encendido/apagado aparte. Así que una consola con SD2SP2 y GC Loader (o Cube ODE),
cuyos juegos viven en el ODE, escribe:

```ini
device_order = ode
```

Dos cosas a tener en cuenta:

- **Un volumen a la vez.** cubiboot no mezcla tarjetas. La entrada que gane lo tiene todo:
  `swiss-gc.dol`, los juegos y el `ipl.bin` si usas uno.
- **El `config.ini` puede estar en cualquiera de ellas.** cubiboot lo busca en cada
  dispositivo que pueda montar, en el orden por defecto de arriba, y lee el primero que
  realmente tenga el archivo — tiene que hacerlo así, porque `device_order` vive *dentro* de
  ese archivo. Si dos tarjetas llevan un `config.ini`, el orden por defecto desempata.

Un **dispositivo MMCE** (un emulador de memory card con su propia microSD, como el
FlipperMCE) sigue sirviendo su memory card mientras cubiboot lee los juegos de la microSD.
Sus entradas van después de los adaptadores SD. Cuando el dispositivo cambia de imagen de
memory card (al seleccionar un juego, ver `disable_mcp_select`), el menú espera a que vuelva.
La microSD es de solo lectura para cubiboot, y para arrancar sus juegos Swiss necesita
soporte MMCE para ese dispositivo.

Las tarjetas del ODE y de la FlippyDrive son de solo lectura para cubiboot. Una consola sin
ninguno de los dos paga una consulta a la unidad por arranque por esas entradas, que se rinde
en cuanto responde una unidad óptica real.

### Apps homebrew

Una carpeta que tiene **`default.dol`** y **`opening.bnr`** juntos se trata como una
aplicación, no como una carpeta. Aparece en la cuadrícula con el banner de su `opening.bnr`,
y pulsar **A** ejecuta el `.dol` directamente en vez de abrir la carpeta.

```
/apps/
  mi-app/
    default.dol     <- lo que se lanza
    opening.bnr     <- nombre, descripción y arte del banner
  otra-app/
    default.dol
    opening.bnr
```

Los dos nombres de archivo son fijos. El banner usa el mismo formato que los discos
originales, así que el título, la descripción y la imagen de 96x32 salen todos de ese archivo.

Una carpeta a la que le falte cualquiera de los dos se comporta como siempre — entras y
navegas. La comprobación cuesta un sondeo de archivo por carpeta mientras se construye la
lista, y las carpetas sin `opening.bnr` se detienen ahí, así que una biblioteca de carpetas de
juegos no se ve afectada.

**Crear el banner.** [`tools/banner-converter/run.py`](../tools/banner-converter) convierte
cualquier imagen en un `opening.bnr`. Descárgalo de este repositorio, pon tu arte junto a él y
ejecuta:

```sh
pip install Pillow
python run.py
```

Elige la opción **2**, responde a las preguntas de título/autor/descripción, y escribe
`output/<nombre>/opening.bnr`. Deja tu `default.dol` junto a ese archivo y la carpeta está
lista para la tarjeta. Mira [su README](../tools/banner-converter) para las reglas de tamaño:
el hueco es de 96×32, así que un logotipo que se ve delgado necesita una fuente más alta, no
más ancha.

¿Prefieres el navegador? El [GameCube Banner Editor & Converter](https://git2358.github.io/GameCube-Banner-Editor-Converter/)
de [git2358](https://github.com/git2358) crea y edita archivos `opening.bnr` como página
web — nada que instalar, recomendado para un banner suelto.

### Iniciar Swiss desde el menú

Cubiboot arranca los juegos encadenando Swiss. Eso convierte a Swiss en un caso especial:
pasárselo a Swiss sería pedirle que cargue una copia de sí mismo, y la consola se reinicia al
menú original de GameCube. Cubiboot lo evita reconociendo a Swiss y ejecutándolo directamente
— pero lo reconoce **por el nombre**, así que el nombre es lo que hay que acertar.

**Ponle un nombre que empiece por `swiss`.** Las mayúsculas dan igual, y lo que venga después
de las primeras cinco letras se ignora, así que `Swiss v0.6r2073` sirve igual que `swiss`.

| Cómo guardas Swiss | Qué tiene que empezar por `swiss` | Ejemplo |
|---|---|---|
| Un `.dol` en cualquier carpeta | el **nombre del archivo** | `swiss-gc.dol`, `Swiss v0.6r2073.dol` |
| Una carpeta de [app homebrew](#apps-homebrew) | el nombre de la **carpeta** | `apps/Swiss v0.6r2073/default.dol` |
| Una imagen de disco | el **nombre del archivo** | `Swiss v0.6r2073.iso` |

En la carpeta de app, solo `default.dol` hereda el nombre de la carpeta — cualquier otro
`.dol` que esté ahí se trata como un programa distinto que casualmente vive junto a Swiss.

Si el nombre no coincide, Swiss se trata como un programa cualquiera: se le pasa al Swiss de
la raíz de tu tarjeta, y la consola vuelve al menú original en vez de arrancar. No se daña
nada, y renombrarlo lo arregla.

Dos cosas que conviene saber:

- **Una app de Swiss arranca aunque no haya `swiss-gc.dol` en la raíz.** Todo lo demás
  necesita ese archivo, porque todo lo demás se arranca a través de Swiss — pero Swiss no
  necesita encadenador. Así que una tarjeta que solo lleve Swiss como app puede arrancarlo,
  que es justo lo que quieres cuando lo que falta es ese archivo de la raíz.
- **Las imágenes de disco no necesitan el nombre en absoluto.** Cualquier imagen de disco
  arranca por el propio apploader de cubiboot, así que un `.iso` de Swiss funciona se llame
  como se llame. La regla del nombre importa para el `.dol` y la carpeta de app, que son las
  formas que pasan por Swiss.

Todo esto es independiente del `swiss-gc.dol` de la **raíz** de la tarjeta, que es la copia
con la que se lanzan los juegos y tiene que estar ahí de todos modos.

### Colores

Todas las claves de color aceptan un código RGB hexadecimal
([selector de color](https://www.w3schools.com/colors/colors_hexadecimal.asp)) o `random`.
`theme_color` es el atajo; el resto son ajustes por elemento que tienen prioridad sobre él.

```ini
theme_color = ff9801   ; naranja en todo
```

| Clave | Qué pinta |
|-------|-----------|
| `theme_color` | Todo lo de abajo, salvo lo que se defina explícitamente |
| `cube_color` | Solo el cubo del logo de arranque |
| `menu_cube_color` | Los cubos / banners de la cuadrícula de juegos |
| `menu_box_color` | El panel de info bajo la lista (nombre, descripción, miniatura) |
| `menu_start_color` | El "PRESS START" grande de la pantalla previa al arranque |

Sin ninguna clave de color obtienes el aspecto original, intacto.

**Los cubos conservan su sombreado.** El IPL trae cuatro tonos por cubo — brillante, atenuado
y una variante seleccionada de cada uno — y `menu_cube_color` mueve todo ese conjunto a tu
color en vez de aplanarlo, así que el cubo seleccionado sigue destacando. También puedes
nombrar una de las seis paletas que el IPL ya tiene, usando los tonos de Nintendo tal cual:

```ini
menu_cube_color = green   ; blue | green | yellow | orange | red | purple (por defecto)
```

Nombrar una paleta *y* definir `theme_color` elige esa paleta y luego la tiñe.

**El panel de info es un degradado, a partir de un solo color.** Es más oscuro abajo y se
aclara hacia arriba hasta el color que elijas, así que `menu_box_color` es ese extremo claro
y el extremo oscuro es tu color al ~20% de luminosidad. El tono y la saturación no cambian,
así que eliges un color y el sombreado se resuelve solo. El extremo oscuro baja mucho más que
el del panel original, porque el original también gira su tono de morado a magenta; aplicar
ese giro a un color arbitrario convierte el degradado en un choque, así que la luminosidad
carga sola con el efecto y tiene que esforzarse más.

**El "PRESS START" grande** lo dibuja el BIOS original, que no ofrece ningún parámetro de
color, así que cubiboot recolorea la paleta de bloques que este lee. Solo se toca el RGB — la
intensidad por bloque que impulsa la entrada y el fundido se deja intacta, así que la
animación no cambia. La línea pequeña `Press START to begin!` de arriba es un dibujo aparte y
siempre queda en blanco.

> [!NOTE]
> Esta opción depende de la revisión del IPL, y están cubiertas las siete revisiones en las
> que cubiboot puede arrancar: NTSC 1.0-001, 1.1, 1.2-001, 1.2-101, PAL 1.0-001, PAL 1.2-101 y
> MPAL. Los demás IPL que el menú reconoce son BIOS NPDP / de kits de desarrollo, que el
> loader se niega a arrancar de todos modos.

> [!NOTE]
> `000000` funciona como negro real, y `random` elige un color nuevo en cada arranque.

### Logo de arranque personalizado

Cambia el texto "GAMECUBE" que aparece bajo el cubo en la animación de arranque por tu
propia imagen:

```ini
[cubeboot]
cube_logo = /logo.raw
```

El archivo es **RGBA8 en crudo, exactamente 352x40 px (56 320 bytes)** — no es un `.png`.
Convierte tu imagen con el [conversor de logo](https://htmlpreview.github.io/?https://github.com/DarthMotzkus/cubiboot-new-ui/blob/main/tools/cube-logo-converter/index.html) — se abre
como página en cualquier navegador, sin instalar nada — o usa
[`png2cubelogo.py`](../tools/cube-logo-converter/), y copia el `.raw` resultante a la
tarjeta. Para dibujar el logo,
[la fuente GameCube de fontmeme](https://fontmeme.com/gamecube-font/) es un buen punto de
partida — pero el PNG igual tiene que pasar por el conversor (un `.png` en la tarjeta se
rechaza; este fork no tiene decodificador de PNG, a diferencia del cubeboot original al que
otras guías se refieren).

Se respeta la transparencia y los colores de tu imagen se usan tal cual. Un archivo que falte
o tenga el tamaño equivocado deja el texto original, así que una conversión mala no puede
romper el arranque.

## Carpetas grandes y el pool de banners

Los banners viven en un pool de memoria baja fijo, limitado a **128 imágenes** (se descartó
el streaming por ARAM — corrompía los banners al cargar). Ese límite define dos modos:

| Archivos en la carpeta | Comportamiento |
|---|---|
| **≤ 128** | Todos los banners quedan residentes. El desplazamiento es instantáneo. El mejor caso para los diseños con banners. |
| **> 128** | El pool se llena y pasa a una **ventana deslizante bajo demanda** — los banners fuera de pantalla se liberan y se releen de la tarjeta al desplazarte. Los nombres siguen apareciendo al instante; solo las imágenes se cargan bajo demanda. |

> [!WARNING]
> En modo bajo demanda el diseño con banners se vuelve lento y **puede fallar** al
> desplazarse. Para una lista muy grande en una sola carpeta, cambia a
> `menu_grid_type = square_icons`. Los nombres de archivo, el último jugado y la carpeta de
> inicio siguen funcionando en ese diseño.

**Consejos**

- Mantén las carpetas por debajo de 128 archivos para un desplazamiento instantáneo.
- Divide bibliotecas grandes en subcarpetas (género, favoritos, próximos a jugar).
- Para una biblioteca grande que quieras mantener en una sola carpeta, usa el diseño de cubos.

El límite de 128 es una salvaguarda. Se puede subir en el código, pero arriesga errores de
falta de memoria.

## Limitaciones conocidas

- La carga de archivos es lenta en FAT32 — usa **exFAT**.
- Ni `ipl.dol` ni `cubiboot.iso` funcionan en **Dolphin**, ni con un IPL.bin configurado.
- En una **FlippyDrive**, `swiss_on_dvd_boot` no funciona — ponlo en `off`, o arrancar un
  disco físico acaba en pantalla negra. Los discos siguen arrancando (de forma nativa, y
  libre de región); los juegos de la SD siguen pasando por Swiss.
- Una **FlippyDrive** necesita firmware **1.4.6-pre-release o superior** — con firmware más
  antiguo el menú aparece pero los juegos no cargan. Mira el [Método 4](#método-4-flippydrive).
- Los diseños con banners pueden fallar en carpetas de más de 128 archivos — mira
  [Carpetas grandes y el pool de banners](#carpetas-grandes-y-el-pool-de-banners).
- **El arranque automático de un disco al encender** no está implementado ni está previsto.
  La BIOS original de la consola ya lo hace, así que con gekkoboot instalado puedes mantener
  **la Cruceta a la Izquierda** (o el botón de reset) al encender para arrancar el IPL original
  en lugar de cubiboot. Ojo: **A no sirve** para esto — gekkoboot lo lee como "carga
  `/a.dol`" y, al no existir ese archivo, vuelve a `ipl.dol`, es decir a cubiboot.

## Compilación

### CI (recomendado)

Cada push compila `ipl.dol` + `apploader.img` + `cubiboot.iso` + `config.ini` +
`cubiboot_picoloader_payload.uf2` y los sube como artefactos. Empujar una etiqueta `v*` publica una
Release de GitHub con esos archivos más `EXTRACT_TO_ROOT.zip`. Mira
[.github/workflows/ci.yml](../.github/workflows/ci.yml).

### Local

La compilación corre en una imagen Docker reproducible (devkitPPC + libogc2/libfat fijados,
solo GameCube) definida en [.ci/Dockerfile](../.ci/Dockerfile):

```sh
docker build -t cubiboot-dev - < .ci/Dockerfile
docker run --rm -v "$PWD":/work cubiboot-dev bash -lc 'cd entry && make clean && make'    # -> cubeboot/cubeboot.dol (ipl.dol)
docker run --rm -v "$PWD":/work cubiboot-dev bash -lc 'bash /work/.ci/build_apploader.sh' # -> apploader.img
docker run --rm -v "$PWD":/work cubiboot-dev bash -lc 'bash /work/.ci/build_iso.sh'       # -> cubiboot.iso (con la marca)
```

<details>
<summary><b>Cómo se produce cada artefacto</b></summary>

<br/>

- **`apploader.img`** — `cubeboot.elf` empaquetado con el
  [packer de swiss-gc](https://github.com/emukidid/swiss-gc/tree/master/cube/packer)
  (variante reboot) y envuelto en una cabecera de apploader de GameCube. Mira
  [.ci/build_apploader.sh](../.ci/build_apploader.sh).
- **`cubiboot.iso`** — una imagen ISO9660 El-Torito de GameCube construida con `genisoimage`
  a partir del `gbi.hdr` de [cubeboot-tools](https://github.com/makeo/cubeboot-tools)
  (rebrandeado al banner de Cubiboot), con el `.dol` del loader como imagen de arranque. Mira
  [.ci/build_iso.sh](../.ci/build_iso.sh).
- **`cubiboot_picoloader_payload.uf2`** — el firmware de
  [PicoLoader](https://github.com/makeo/PicoLoader) con `cubiboot.iso` incrustado como
  payload, replicando el conversor de PicoLoader de makeo. Mira
  [.ci/make_picoloader_uf2.py](../.ci/make_picoloader_uf2.py).

</details>

## Créditos

Este proyecto se apoya en el trabajo de otros — lo siguiente **no** es original de este fork:

- [cubeboot](https://github.com/OffBroadway/cubeboot) de [TeamOffBroadway](https://github.com/OffBroadway) — el loader IPL de GameCube original. (GPL-2.0)
- [cubiboot](https://github.com/makeo/cubiboot) de [makeo](https://github.com/makeo) — el fork para SD2SP2 / SD Gecko en el que este se basa. (GPL-2.0)
- El **menú en cuadrícula con banners** (`custom-loader-menu`) de [Ben Hetherington](https://github.com/BenHetherington), portado desde cubeboot. (GPL-2.0)
- [Swiss](https://github.com/emukidid/swiss-gc) de [Extrems](https://github.com/Extrems), [emukidid](https://github.com/emukidid) y colaboradores — el cargador de juegos/apps que cubiboot encadena. (GPL-2.0)
- [PicoLoader](https://github.com/makeo/PicoLoader) de [makeo](https://github.com/makeo) — el ODE RP2040 al que apunta el `.uf2`. (GPL-2.0)
- [apploader / cubeboot-tools](https://github.com/makeo/cubeboot-tools) (GPL-2.0)
- [packer](https://github.com/emukidid/swiss-gc/tree/master/cube/packer) (de Swiss) — usado para construir `apploader.img`. (GPL-2.0)
- La opción de configuración **`default_folder`** de [wins1ey](https://github.com/wins1ey), vía el fork [Hazado/cubiboot](https://github.com/Hazado/cubiboot) ([merge](https://github.com/Hazado/cubiboot/commit/c91066b4889346fec288393f6a9fe41304652e49)) — portada a este fork. (GPL-2.0)
- El driver de bloques de la **SD del ODE GC Loader / Cube ODE**, obtenido por ingeniería inversa de una compilación `cubiboot-gcldr.iso` y contrastado con `DVD_LowGcodeRead` de libogc2. (GPL-2.0)
- Para el desglose completo, mira el [CREDIT.md](https://github.com/makeo/cubiboot/blob/main/CREDIT.md) del upstream y el [CREDIT.md](../CREDIT.md) de este fork.
