# Stormakt 3020 för PS4

Fristående port av NichlasEk/WaylandForge, tagg v0.1.0-alpha.1, commit 3ab5f151ec92107d47a052287e6633f13ff8be7b. Installationsfilen ligger i dist/Stormakt3020-PS4-0.07.pkg.

Options öppnar huvudmenyn under strid med Åter till uppdraget förvalt. Tryck Options igen för att fortsätta. Styr med styrkorset eller vänster spak. Kryss skjuter, cirkel använder alternativeld och fyrkant sänker farten. I pekarlägen flyttas markören med höger spak eller pekplattan. R2 och L2 är vänster respektive höger klick.

I Silverkroppens RTS-del flyttar vänsterspaken markören. Håll L2 och dra en ruta, släpp för att välja trupperna och tryck kryss på marken för att ge en förflyttningsorder.

## Bygge

Kör `python3 tools/build.py` i projektmappen. Bygget använder OpenOrbis, clang, lld, .NET 8 SDK och dess Mono WASI-runtime, w2c2, CMake, ffmpeg och ImageMagick. Sätt OO_PS4_TOOLCHAIN och STORMAKT_RUNTIME för andra installationsvägar. W2C2_SOURCE kan peka på en befintlig checkout av byggskriptets låsta revision.

StormaktGame.cs kommer från originalets Program.cs och innehåller kampanjen, spelreglerna och renderingen. Program.cs kör Step och Render en gång per speltick. PS4-värden läser DualShock 4, skalar bilden med Vulkan på GPU:n och presenterar via VideoOut och spelar PCM via AudioOut. Musik, röster och effekter väljs av spelets ljudhändelser. Spritepaket och musik kommer från den lokala Linux-releasen. Ljudeffekter och radiorepliker kommer från samma källtagg. Sparfiler och startlogg skrivs under /data/stormakt3020.

0.03 använder även PS4-biblioteken under Doom3-Ps4/build/native. STORMAKT_VULKAN_STACK kan ange den byggda grafikstackens sökväg. Version 0.02 ligger kvar i dist som återgång.
