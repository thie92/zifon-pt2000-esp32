# Comando Wi-Fi per testa Zifon PT2000

Un ESP32 con due radio nRF24L01+ prende il posto del telecomando della testa motorizzata Zifon PT2000, senza aprirla. Si comanda dal browser del telefono ed esegue da solo sequenze di scatti per foto a mosaico, panoramiche e sferiche.

**Stato: in prova.** La testa obbedisce ai comandi e comunica i suoi angoli. Restano da verificare sul campo la precisione delle sequenze, la scala degli angoli e lo scatto della macchina. Fai le prime prove senza macchina montata.

**[Istruzioni passo per passo, con le schermate](docs/ISTRUZIONI.md)**

<img src="docs/schermate/01-area.png" width="250" alt="Pagina di comando"> <img src="docs/schermate/06-sequenza.png" width="250" alt="Sequenza in corso"> <img src="docs/schermate/10-sferica.png" width="250" alt="Modalità sferica">

## Cosa fa

- Joystick, passi da 0,5° e ritorno a una posizione
- Mosaico su un'area, panoramica fino a 360° e sferica, calcolati da focale, sensore e sovrapposizione
- Sequenza eseguita dall'ESP32: continua anche se il telefono si spegne, va in pausa se perde la testa
- Ripetizione dei singoli scatti venuti male
- Taratura dei gradi, inversione degli assi e aggiornamento del programma dalla pagina

## Cosa serve

- ESP32 NodeMCU-32S (38 pin) o simile
- 2 moduli nRF24L01+ con antenna e 2 adattatori da 5 V a 3,3 V
- Breadboard e cavetti

![Schema di montaggio](docs/schema-montaggio.png)

GPIO32 va alto durante lo scatto: è facoltativo, per un cavo con fotoaccoppiatore.

## Come si installa

Serve [PlatformIO](https://platformio.org).

1. **Trova l'indirizzo della tua testa.** Il nostro è già inserito, ma il tuo può essere diverso. Carica `strumenti/trova-testa`, apri il monitor seriale a 115200, premi BOOT e muovi il joystick del telecomando originale. Annota indirizzo e canale.
2. Scrivili in `src/impostazioni.h` e **cambia la password del Wi-Fi**.
3. Dalla cartella principale esegui `pio run -t upload`.
4. Spegni il telecomando originale, accendi la testa, collega il telefono alla rete dell'ESP32 e apri `http://192.168.4.1`.
5. Prosegui con le [istruzioni](docs/ISTRUZIONI.md): direzioni, taratura e primo scatto.

Usalo solo con una testa tua.

## Com'è fatto

| Percorso | Contenuto |
|---|---|
| `src/zifon.cpp` | radio, Wi-Fi e server |
| `src/guida.h` | posizionamento e sequenze, indipendente dall'hardware |
| `src/pacchetti.h` | decodifica dei pacchetti radio |
| `pagina/index.html` | pagina di comando |
| `docs/ISTRUZIONI.md` | istruzioni con le schermate |
| `docs/PROTOCOLLO.md` | quello che sappiamo del protocollo della PT2000 |
| `prove/` | prove su computer con una testa simulata |

Per le prove (servono g++, Python e Playwright):

```sh
cd prove
g++ -O2 -o prova_pc prova_pc.cpp && ./prova_pc
g++ -O2 -shared -fPIC -o libguida.so prova_pc.cpp && python3 prova_pagina.py
```

## In English

Wi-Fi controller for the Zifon PT2000 pan/tilt head: an ESP32 and two nRF24L01+ modules replace the original remote, with a phone web page for gigapixel mosaics, panoramas and spherical photos. Work in progress. The PT2000 uses the same command set Joe Desbonnet documented for the PT5000, but our unit has a different address, a different channel and an 11-byte payload: see [docs/PROTOCOLLO.md](docs/PROTOCOLLO.md). Find your own address with `strumenti/trova-testa`, then edit `src/impostazioni.h`. Code comments and UI are in Italian.

## Crediti

- **[Joe Desbonnet](https://github.com/jdesbonnet)**, autore di [zifon_pt5000](https://github.com/jdesbonnet/zifon_pt5000) (Apache-2.0). Ha decifrato il protocollo radio della PT5000: senza il suo lavoro questo progetto non esisterebbe.
- **Thierry Vuillermoz**, [Vuillermozfoto](https://www.vuillermozfoto.it): idea, montaggio e prove sulla PT2000.
- **Claude** (Anthropic): scrittura del codice.
- **ParaType**: carattere PT Sans Narrow (SIL OFL 1.1), qui in un sottoinsieme rinominato.

Progetto indipendente, non collegato a Zifon.

## Licenza

[Apache-2.0](LICENSE), con le attribuzioni in [NOTICE](NOTICE). Il nome Vuillermozfoto e il logo VT sono esclusi: se pubblichi una tua versione, sostituiscili.
