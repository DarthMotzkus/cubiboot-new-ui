<!--
STANDING BLOCK -- the quoted block at the very BOTTOM of this file goes LAST in every
release, verbatim, after the compare link. Do not move it back to the top and do not
reword it.

The ">>" prefix is deliberate: it renders as a quote, which sets it apart from the release's
own notes as a standing notice rather than something that changed in this version.

Why the bottom: it still matters (apploader.img contains a whole second copy of the loader,
so anyone who replaces only the loader keeps reaching the previous version through In-Game
Reset, and nothing on the console says so) — but at the top it read as this version's
headline and pushed the actual news below the fold. As a closing notice it stays visible
without stealing the release.

Only the "What's new" notes and the compare link get rewritten each release.

The "**Build:**" line (swiss-gc commit behind apploader.img, toolchain image) is NOT in this
file: ci.yml generates it at release time and inserts it just before the standing block.
Do not add it by hand.
-->

## What's new in v1.14.0: Christmas Edition 🎄

**This year's present is rumble.** 🎁 Press **START** to launch a game or an app and the controller answers with a half-second rumble.

* **Games and apps alike.** Anything you start from the list rumbles, a game or a homebrew app.
* **Real discs too.** The disc screen rumbles the same way when you press START on a disc.
* **Every connected controller joins in**, not only the one that pressed START.
* **Nothing to set up.** It is always on, with no `config.ini` option to add.

Merry Christmas, and happy gaming!

**Full Changelog:** [v1.13.0...v1.14.0](https://github.com/DarthMotzkus/cubiboot-new-ui/compare/v1.13.0...v1.14.0)

>>## Updating from an earlier release?
>>`apploader.img` carries its own complete copy of the loader. If you set up **In-Game Reset**, replace `swiss/patches/apploader.img` as well as the loader itself, both from this release — otherwise a cold boot lands on the new menu while In-Game Reset keeps returning to the old one, with nothing to warn you. If you never installed it, replace the loader and you are done. On a **FlippyDrive** none of this applies: it never uses `apploader.img` — its In-Game Reset is a plain reboot, so the loader in the drive's flash is the only thing to replace. Details: [Updating](https://github.com/DarthMotzkus/cubiboot-new-ui/blob/main/docs/INSTALL.md#updating).
