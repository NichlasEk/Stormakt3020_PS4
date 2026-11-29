# PS4 0.01, 2026-11-28

Originalet är NichlasEk/WaylandForge v0.1.0-alpha.1. PS4-värden använder spelets Step/Render, VideoOut, AudioOut och Pad.

shadPS4 stannade först när Mono öppnade System.Private.CoreLib.dll. WASI-spårningen rapporterade 8 216 byte för filen på 4 204 816 byte. Porten översätter nu Orbis filmetadata till de fält som WASI läser. Efter rättningen laddades spritepaketet och menymusiken.

PkgTool.Core validerade PKG:n. Spelfilerna och körfilen lästes tillbaka och jämfördes med paketeringsunderlaget. shadPS4 v0.18.0 startades från den extraherade körfilen, passerade 120 bildrutor och tog emot Options i kampanjmenyn via emulatorns tangentbordsmappning. Stora Bält startade och öppnade Ebbas radioreplik, stridsmusiken och ljudet för en träff på skeppet. Fysisk PS4, ljudupplevelse, sparning och senare banor återstår att testa.

Paketets SHA-256 är 8e448df3947150ac77610a99ed527b85c3f14750f048b1a001ecad07a236641e.

## PS4 0.02

Den nya hemskärmsikonen skapades med inbyggda ImageGen och spelets ursprungliga logotyp som referens. Originalbilden ligger i `assets/stormakt-cover.png`. Den extraherade ICON0_PNG från PKG:n är identisk med paketeringsunderlaget, 512 × 512 pixlar, RGB, 8 bitar per färgkanal. PARAM_SFO anger STMK03020, APP_VER 0.02 och CATEGORY gd. PkgTool.Core godkände paketets integritets- och signaturkontroller. Körfilens SHA-256 är identisk med den emulatorprovade 0.01.

Bildprompt (ImageGen):

> Square full-bleed game cover for a PS4 home screen tile. Keep the supplied ornate blue enamel and gold STORMAKT 3020 logo as the unmistakable title across the lower third, crisp and legible. Above it a massive royal Swedish space ironclad sweeps toward the viewer across the Stora Bält nebula, three-crowns blue and brass heraldry, cold turquoise engine trails against a hot amber planetary sunrise. Bold dramatic painted 1990s arcade box art. One iconic silhouette. Square 1:1, no border or additional lettering.

## PS4 0.03

Användaren bekräftade att 0.02 fungerar på fysisk PS4 och rapporterade låg bildfrekvens. I 0.03 läser en GPU-shader den färdiga 400 × 280-texturen med närmaste granne och skalar till samma 1028 × 720-visningsyta. Spelkärnan klipper sprites före pixelbearbetning och kan kopiera helt opaka rader sammanhängande. AudioOut har en egen tråd med en begränsad PCM-kö.

Två körningar i samma shadPS4-profil, en per version, startade Stora Bält. Menytiden varierade. De första två hela intervallen efter banans deploy-ljud, 119 bildväxlingar per intervall, gav för 0.02 median 44,23 fps (2 682 779 och 2 698 814 µs) och för 0.03 median 59,49 fps (2 017 287 och 1 983 796 µs). Mätningen gäller hela ändringspaketet och innefattar bildväntan. Spelbilden med skepp, HUD och Ebbas radioreplik kontrollerades visuellt. Separat desktopkontroll gav identiska pixeldata över 240 spelbilder med start och skjutning. Fysisk mätning av 0.03 återstår.

## PS4 0.04

Vid startfelet på fysisk PS4 var SHA-256 för installerade /user/app/STMK03020/app.pkg identisk med levererade 0.03. FTP rapporterade senaste ändring av startup.log 19:56:22 UTC och av installerade paketet 20:09:45 UTC. Loggen hade endast en äldre start till 120 bildrutor. Ingen kraschdump låg i /data/sce_coredumps. Senaste posten i systemets felhistorik föregick installationen.

En jämförelse av programhuvudena i paketerade eboot.bin visade ett dubblerat skrivbart PT_LOAD vid samma adress i 0.03. Den fungerande 0.02 hade ett enda sådant segment. 0.04 använder OpenOrbis create-fself vid f2da6229684ce320f673c06fceac9c218f621788 och kontrollerar att laddningssegmenten är åtskilda. Första loggraden innehåller versionsnumret. Diagnosen av laddningsfelet på fysisk konsol är preliminär tills 0.04 har provats.

## PS4 0.05

0.04 fungerar på fysisk PS4 enligt användaren, som rapporterade hackande ljud. I senaste fysiska startloggen tog 119 tick återkommande cirka 3,97 sekunder. Gamla mixern levererade endast 800 stereosampel per speltick, omkring 24 kHz vid 30 fps, och ljudtråden skickade tystnad när kön tömdes.

0.05 mixar på AudioOut-tråden, 1 024 stereosampel per block vid 48 kHz. Speltråden byter ljud under ett kort lås och läser in WAV utanför låset. GPU-presentationen driver inte ljudklockan. Den extraherade körfilen provades i shadPS4 med 30 Hz vblank. Analys av den isolerade ljudutgången matchade tre punkter i menymusiken med samma tolv sekunders avstånd som i originalfilen. PKG och FTP-återläsning verifierades. Uppspelning på fysisk PS4 återstår.

## PS4 0.06

Options öppnar fälttågsmenyn under strid och markerar ”Åter till uppdraget”. Menyn håller uppdraget och ljuduppspelningen pausade. I desktopkontrollen för fälttåg 1, 2, 3, 4, 5 och 7 öppnades menyn efter 100 tick. Testet höll Options nedtryckt, besökte Silverkroppens undermeny och återgick till uppdraget. Bilden vid återgång och följande 160 spelbilder matchade referenskörningen. Ljudhändelserna bekräftade paus och återupptagning.

PS4-värden ritar genomskinliga sprites och skalar sprites direkt i den låsta spelbildens minne under ett synkront anrop. Ljudeffekternas PCM återanvänds med separat uppspelningsposition per röst. I ett isolerat Linux-test med samma w2c2-runtime ritades 96 fiende- och skottsprites per bild under 180 bilder. Efter en uppvärmning tog tre körningar 707, 708 och 705 ms för 0.05 respektive 84, 84 och 81 ms för 0.06. Bildkontrollsummorna var identiska. En separat körning av de båda paketerade spelkärnorna med 360 hela bilder från meny och strid i Stora Bält gav samma SHA-256 för bildströmmen.

Det extraherade 0.06-paketet nådde 1 200 bilder i shadPS4 och loggade att den nya spriteritaren användes. Den isolerade mätningen gäller spriteritarens arbete på byggdatorn. Bildtider i strider med många sprites på fysisk PS4 återstår att mäta.

## PS4 0.07

I Silverkroppens RTS-del skrev handkontrollens absoluta pekarposition över vänsterspakens förflyttning varje tick. RTS-markören använder nu världskoordinater, analog hastighet och samma position för markering, kantpanorering och order. L2 håller urvalsrutan öppen. Testet drog över en kameragräns, valde två enheter av tre, släppte L2 och gav de markerade trupperna en formationsorder med kryss. Ett kort L2-tryck på tom mark avmarkerade gruppen.

Terrängbilden återanvänds mellan kameraförflyttningar. PS4-värden ritar gånganimationen och spegelvända sprites. En Linux-körning med portens w2c2-runtime, 40 marscherande trupper och 100 RTS-bilder per prov gav följande medianer över tre prov efter uppvärmning. Renderingen tog 1 640 ms i 0.06 och 269 ms i 0.07. Med simulering och rendering tog de 100 tickarna 1 748 respektive 310 ms. Kontrollsummorna för provtagna pixlar i spelytan matchade mellan versionerna vid varje prov. Den medvetet ändrade hjälptexten uteslöts.

Det extraherade paketet startade Silverkroppen i shadPS4. Loggen visade banans musik, radiorepliker och 1 200 spelbilder. FTP-återläsningen från .229 matchade lokalt SHA-256. Bildfrekvens och spakkänsla på fysisk PS4 återstår att prova.
