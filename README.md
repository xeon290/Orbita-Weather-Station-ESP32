# ORBITA — Meteo Internet per ESP32 ideaspark 1,9″

**Nemanja Cvetkovic** · [Guida alla configurazione / Setup guide (PDF)](docs/Orbita-Guida.pdf)

Italiano · pagine 1–5 | English · pages 6–10 | Pulsante D19: integrazione IT a pagina 11 / EN addendum on page 12

Firmware per ESP32-WROOM-32 con schermo ST7789 da 170×320 pixel. Nessun sensore aggiuntivo: i dati arrivano da Open-Meteo. Dashboard web e display hanno un tema spaziale con stelle, sfumature viola, accenti ciano, fucsia e oro. Il display include temperatura con font grande e icone per le condizioni meteo.

## Primo avvio

1. Compila e carica il firmware via USB con PlatformIO (ambiente `ideaspark19`).
2. Dal telefono collegati alla rete **Orbita-Setup**, password **MeteoSetup32**.
3. Apri **http://192.168.4.1**. Se il telefono segnala assenza di Internet, resta collegato a questa rete.
4. Nel portale Wi-Fi scegli **Configure WiFi**, seleziona la tua rete e inserisci la sua password. ESP32 usa Wi-Fi a **2,4 GHz**.
5. Dopo la connessione, ricollega il telefono alla stessa rete di casa. Sul display appare l'indirizzo **WEB http://…**: aprilo nel browser.
6. Cerca una città nella pagina e seleziona il risultato corretto. Nome, regione e paese aiutano a distinguere gli omonimi.

Città, coordinate e credenziali Wi-Fi restano nella memoria della scheda anche dopo lo spegnimento. Non serve inserire password nel sorgente, né una chiave API per l'uso personale non commerciale previsto dalle API pubbliche.

## Segnale orario

Il buzzer attivo su **D33 (GPIO 33)** suona quando il segnale è alto. Per un modulo con logica invertita, imposta `ON_LEVEL` su `LOW` in `include/buzzer.h`.

Dopo la sincronizzazione NTP e la ricezione del fuso orario della città, a ogni ora esatta viene emesso un bip di 500 ms. Alle 12:00 e alle 00:00 il segnale è sostituito da due bip di un secondo ciascuno con una pausa di 250 ms. Il cambio di città non genera un bip.

Premi **Test buzzer** nella dashboard per un bip di 500 ms, anche prima di scegliere la città. La pagina conferma l’invio del comando. Per verificare il suono occorre ascoltare la scheda.

## Pulsante di riavvio su D19

Collega un pulsante **normalmente aperto** tra il pin **3V3** della scheda e **D19 (GPIO19)**:

```text
3V3 -------- [ pulsante N.A. ] -------- D19 / GPIO19
                                         |
                                  [10 kohm, opzionale]
                                         |
                                        GND
```

**Usa solo 3,3 V: non collegare 5 V, VIN, 12 V o 24 V a D19.** Il firmware abilita il pull-down interno; la resistenza esterna da 10 kohm verso GND è opzionale e aiuta a mantenere stabile l'ingresso. Se usi un segnale esterno deve essere logico a 3,3 V e condividere GND con la scheda.

Quando premi il pulsante, un livello HIGH stabile per 80 ms provoca un **riavvio software**. Città e credenziali Wi-Fi restano salvate. Il controllo funziona anche durante le richieste HTTPS e la configurazione Wi-Fi. Se il pulsante è tenuto premuto all'accensione o dopo il riavvio, devi prima rilasciarlo: questo evita un ciclo di riavvii.

GPIO19 è libero nella configurazione di questo progetto: il display usa SPI con MISO disabilitato. Non collegare altri dispositivi che pilotino D19 mentre usi il pulsante.

Riferimenti: [GPIO e pull-down ESP32](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/gpio.html), [datasheet ESP32](https://documentation.espressif.com/esp32_datasheet_en.pdf).

## Cambiare rete dal web server

Premi **Scegli o cambia rete Wi-Fi** nella dashboard. La pagina meteo viene sospesa per aprire il portale di configurazione. Collegati di nuovo a **Orbita-Setup** e apri **http://192.168.4.1** per scegliere una rete e la password. Torna poi sulla rete scelta e usa il nuovo indirizzo mostrato sul display.

Il portale resta aperto per 180 secondi. Se non salvi, le credenziali precedentemente salvate non vengono cancellate. Se la scheda non riesce a collegarsi all'avvio, apre automaticamente il portale; alla scadenza si riavvia e riprova. Puoi riaprirlo anche tenendo premuto **BOOT per 3 secondi dopo l'avvio**. Non tenerlo premuto mentre accendi la scheda, perché il chip potrebbe entrare in modalità programmazione.

## Compilare e caricare

Apri questa cartella con VS Code e l'estensione PlatformIO, poi usa **Build** e **Upload**. Oppure:

```powershell
pio run
pio run --target upload
pio device monitor --baud 115200
```

PlatformIO scarica piattaforma e librerie dichiarate in `platformio.ini`. Il caricamento USB può sostituire la demo presente sulla scheda. Se necessario, seleziona la porta seriale corretta nelle impostazioni di PlatformIO. Questo progetto non carica automaticamente il firmware.

## Dati e funzionamento

- Tema automatico sul display e sul web: chiaro di giorno, scuro di notte, secondo il campo `is_day` di Open-Meteo per la città selezionata. Non dipende dall'orario o dal fuso del telefono.
- Sfondi diversi per sereno, parzialmente nuvoloso, nuvoloso, nebbia, pioggia, neve e temporale. Di notte il sereno mostra luna e stelle; il nuvoloso mostra nuvole su cielo scuro. Di giorno i testi diventano scuri per mantenere il contrasto.
- Sfondi animati: nuvole in movimento, pioggia e neve che cadono, nebbia che scorre, raggi solari e stelle con variazioni di luminosità. Il display aggiorna la grafica fino a 5 volte al secondo con un buffer a fasce da circa 10 KB. Durante le richieste HTTPS sincrone l'animazione può fermarsi per alcuni secondi.
- Orologio grande `HH:MM` sul display e `HH:MM:SS` sul web, con data `GG/MM/AAAA` accanto all'ora. Sono sincronizzati via NTP e corretti con il fuso della città fornito dall'API. Prima di conoscere ora e fuso mostrano trattini. Il web mantiene l'orologio in movimento tra un aggiornamento e l'altro e rispetta la preferenza di movimento ridotto per gli sfondi.
- Il simbolo °C è più grande e si posiziona subito dopo il valore misurando la larghezza del testo; temperature negative e valori più larghi vengono adattati allo spazio disponibile.
- Il tema si aggiorna insieme ai dati ogni 10 minuti; senza nuovi dati mantiene l'ultimo tema disponibile e segnala i dati non aggiornati.
- Temperatura in °C, umidità in %, vento in km/h, pressione al livello del mare in hPa e descrizione meteo.
- Aggiornamento automatico ogni 10 minuti; nuovo tentativo dopo 1 minuto in caso di errore.
- L'ora accanto alla scritta METEO è quella dell'ultimo dato ricevuto. È distinta dall'orologio corrente in evidenza; nella pagina web è indicata anche la data corrente della città.
- I dati precedenti rimangono visibili con avviso se la rete o il servizio non risponde; cambiando città, i dati della città precedente vengono rimossi.
- La scelta della città non avvia una connessione dal telefono alle API: richieste e verifica HTTPS vengono effettuate dall'ESP32.
- HTTPS verifica il certificato tramite ISRG Root X1. È richiesta la sincronizzazione NTP dell'ora. Il certificato pubblico è in `include/root_ca.h`; se il fornitore cambia autorità di certificazione, potrebbe essere necessario aggiornarlo.
- Durante una richiesta HTTPS la pagina può attendere alcuni secondi: questa prima versione usa un server sincrono.
- Il display usa un font ASCII: alcuni caratteri accentati nei nomi delle città possono apparire come `?`. La pagina web mantiene i nomi completi.

La dashboard è pensata per la rete locale e non include un login. Non pubblicare direttamente la porta 80 del router. L'accesso da fuori casa non è configurato in questa versione.

## Collegamenti display verificati sul riferimento del produttore

| Segnale | GPIO |
| --- | --- |
| MOSI | 23 |
| SCLK | 18 |
| CS | 15 |
| DC | 2 |
| RESET | 4 |
| Retroilluminazione | 32 |

Il display è già collegato sulla scheda. Il firmware usa orientamento orizzontale 320×170 e rotazione 1; se risulta capovolto, cambia `lcd.setRotation(1)` in `lcd.setRotation(3)` in `src/main.cpp`.

## Fonti

- [Esempio ideaspark ESP3219LCD con pin e risoluzione](https://github.com/GJKJ/ESP3219LCD/blob/main/ESP3219LCD.ino)
- [Open-Meteo: API meteo e codici WMO](https://open-meteo.com/en/docs)
- [Open-Meteo: ricerca località, dati GeoNames](https://open-meteo.com/en/docs/geocoding-api)
- [WiFiManager: portale di configurazione](https://github.com/tzapu/WiFiManager)

I dati sono stime dei modelli meteo online, non misure eseguite dalla scheda. L'aspetto e il funzionamento su hardware devono essere verificati dopo il caricamento.
