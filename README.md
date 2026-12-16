![Anteprima del display GiPi-PAD](documentazione/gipi-pad.png)

# GiPi-PAD

Macropad personalizzato con firmware QMK e configurazione tramite VIA, basato su Pro Micro 5 V / 16 MHz.

## Caratteristiche

- 16 tasti, due encoder con pulsante e slider analogico.
- Quattro layer configurabili, con cambio layer dalla manopola sinistra.
- Display OLED con icone e animazioni; LED WS2812B con colore per layer.
- Slider configurabile per layer, anche per il volume con movimento relativo.

## Configurazione

1. Carica sulla Pro Micro il [firmware QMK](qmk/macropad_via.hex).
2. Apri [VIA](https://usevia.app/), abilita **Design** nelle impostazioni e carica la [definizione VIA](qmk/macropad/via.json).
3. In **Configure** personalizza tasti, manopole, slider, LED e display.

Per collegamenti, compilazione e dettagli consulta la [guida QMK](qmk/README.md). La versione più recente del firmware è compilata, ma le ultime modifiche attendono il caricamento e la prova sul dispositivo.

## Cartelle

- [`qmk/`](qmk/) — firmware attuale e definizione VIA.
- [`documentazione/`](documentazione/) — schemi e anteprime del display.
- [`fusion/`](fusion/) — bozza del contenitore per Fusion 360.
- [`firmware/`](firmware/) — vecchia bozza Arduino, conservata per riferimento.
