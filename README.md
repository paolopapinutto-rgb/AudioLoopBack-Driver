# AudioLoopBack - driver

Due cavi audio virtuali stereo (48 kHz, 32 bit) per Windows, da usare con AudioLab - AudioLoopBack.
Quello che un programma suona in **Cavo 1** esce, identico, dall'ingresso **Cavo 1**. Lo stesso per **Cavo 2**.

Uso personale. Il driver ha una firma di prova: Windows lo carica solo in modalità test
(Secure Boot spento e `bcdedit /set testsigning on`).

Funziona da Windows 10 versione 2004 (build 19041) in poi, solo x64.

## Installare e togliere

Nello zip della release: `Installa.cmd`, `Togli.cmd` e `LEGGIMI.txt` con i passi.

## Com'è fatto

Parte da [simpleaudiosample](https://github.com/microsoft/Windows-driver-samples/tree/main/audio/simpleaudiosample)
di Microsoft (licenza MS-PL, in `LICENZA.txt`). Che cosa cambia:

- `Source/Main/cavo.h`: il cavo, provato anche fuori dal kernel con `prove/prova_cavo.cpp`
- `Source/Main/cavi.cpp`: i due cavi, ognuno con il suo lucchetto
- tolti il generatore di toni e il salvataggio su file dell'esempio
- due coppie di dispositivi invece di una, tutte a 32 bit
- volume e muto li gestisce Windows
- la lista delle notifiche si modifica solo con il lucchetto preso
- il contenuto protetto da DRM nel cavo diventa silenzio

## Firma

A ogni compilazione si crea un certificato nuovo e la sua chiave privata si butta:
nessuno può riusarlo per firmare altro.
