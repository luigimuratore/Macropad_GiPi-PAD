# Firmware QMK + VIA

Firmware per Pro Micro ATmega32U4 a 5 V / 16 MHz, bootloader Caterina. Compilato usando QMK commit `261e936c14c7b732a2fd6c9bd2a5ac4f405a987f`. Una versione precedente è stata provata sul dispositivo; le ultime modifiche sono compilate ma attendono il caricamento e la verifica su hardware.

ID USB 1209:0001 riservato ai test privati: non è unico, può entrare in conflitto con altri dispositivi di test e non va usato per dispositivi distribuiti o venduti.

## Collegamenti previsti

Righe dall'alto verso il basso: 4, 5, 6, 9; colonne da sinistra a destra guardando il pannello dal davanti: 7, 8, 10, 16. Fascetta dei diodi verso le righe. Encoder 1: CLK 0, DT 1, pulsante A1 verso GND; encoder 2: CLK 14, DT 15, pulsante A2 verso GND. OLED I²C SDA 2, SCL 3, SSD1306 128×64 indirizzo 0x3C. La numerazione qui è quella serigrafata Arduino, non i nomi delle porte MCU in QMK. Gli schemi precedenti e il firmware Arduino originario usano la vecchia mappatura.

La disposizione in VIA rappresenta il lato frontale; il disegno fornito rappresenta il retro, quindi destra e sinistra sono invertite. Posizione fisica delle manopole e direzione di rotazione sono da verificare. Lo slider analogico su A0 invia comandi relativi volume su/giù quando viene spostato; non legge il volume reale del computer. Collegare OTA ad A0, VCC e GND prima di usare questa build. Il verso dipende dal cablaggio. Il LED indirizzabile su A3/F4 è configurato per un singolo LED compatibile WS2812 (GRB): ciano, arancione, viola o verde in base al layer, a bassa luminosità; rosso dopo tre controlli consecutivi falliti dell’OLED I²C a 0x3C. Non rileva tutti gli errori. Tipo e cablaggio della striscia vanno confermati.

## Caricamento

1. Installare [QMK Toolbox](https://github.com/qmk/qmk_toolbox/releases) e aprire `macropad_via.hex`.
2. Mettere la Pro Micro in bootloader Caterina, normalmente collegando brevemente RST a GND due volte rapidamente. Verificare che Toolbox rilevi il bootloader e premere Flash. La procedura può variare in base al clone.
3. Attendere la fine del caricamento. In caso di difficoltà, ripetere il doppio reset e il flash; non sostituire il bootloader.

## Configurazione VIA

1. Aprire https://usevia.app/ in un browser compatibile WebHID, ad esempio Chrome.
2. In Settings abilitare la scheda Design. In Design caricare `macropad/via.json`: è una definizione locale per questa tastiera personalizzata.
3. Autorizzare la connessione al Macropad e aprire Configure. Selezionare layer, tasto o manopola, poi assegnare il comando. Le impostazioni vengono conservate nella EEPROM del dispositivo.
4. La pressione della manopola sinistra scorre i layer 0, 1, 2, 3 e ritorna a 0. La funzione è esposta in VIA come Cambia layer. Alla prima accensione il vecchio TG(1) sul primo tasto viene rimosso solo se ancora presente; gli altri comandi di quel tasto vengono conservati. La rotazione delle manopole resta configurabile da VIA; la pressione della manopola destra conserva la propria assegnazione. Le assegnazioni di tasti e manopole possono essere personalizzate separatamente per layer.
5. Testare ogni tasto, pressione e rotazione con il tester di VIA. Se la disposizione o il verso non corrispondono, correggere dopo aver verificato il cablaggio reale.

Una combinazione di tasti può richiedere un keycode con modificatori o una macro VIA; azioni particolari dipendono anche dal sistema operativo e dall'applicazione. Le funzioni e lo spazio per le macro sono limitati dal dispositivo.

## Ricompilare

Copiare la cartella `macropad` in `qmk_firmware/keyboards/macropad`, quindi eseguire `qmk compile -kb macropad -km via`. Conservare coerenti VID/PID e coordinate di matrice nel firmware e nella definizione VIA.

I tre segnaposto grafici (slider, schermo, LED) appaiono come tasti fittizi in VIA: non sono tasti fisici, non assegnare loro funzioni. I segnaposto dello schermo e del LED condividono la stessa posizione non usata della matrice. La loro resa in VIA non è stata verificata.

## Impostazioni personalizzate VIA

Dopo aver caricato questa versione del firmware, ricaricare `macropad/via.json` nella scheda Design. In Configure: RGB LED sceglie uno dei 16 colori per ogni layer e la luminosità; Display OLED controlla animazione, velocità, luminosità e icona per layer; Slider permette di scegliere per ciascun layer tra volume, pagina, fotogramma, zoom Mac e disattivato, oltre a invertire il verso o disattivarlo globalmente. Al cambio di layer/funzione lo slider acquisisce la posizione senza inviare comandi. Le impostazioni sono salvate nella memoria utente esistente senza cambiare la posizione della keymap. Il rosso segnala la mancata risposta dell’OLED e ha priorità anche con LED spento.

Il menu Display OLED → Icone per layer permette di scegliere tra dieci icone per ciascun layer, incluse versioni monocromatiche semplificate di DaVinci Resolve e Fusion 360. Non rileva automaticamente il programma attivo sul Mac. Il comando Cambia layer, assegnato alla pressione della manopola sinistra, si può riassegnare tramite VIA. Alla prima accensione le pressioni della manopola sinistra vengono aggiornate su tutti i layer; ogni altra impostazione viene conservata, salvo i vecchi TG(1) sul primo tasto.

Nel layer 3 la rotazione della manopola sinistra viene impostata su freccia sinistra/destra solo se nel layer 3 aveva ancora i valori predefiniti volume giù/su; una configurazione personalizzata viene conservata. In DaVinci Resolve le frecce sono scorciatoie predefinite per spostarsi di un fotogramma: dipende dal focus della finestra e dalle scorciatoie dell’utente.

Display: schermata monocromatica GiPi-PAD con icona e numero del layer; animazione e icona restano configurabili da VIA. Non mostra l’ora o l’app attiva.
