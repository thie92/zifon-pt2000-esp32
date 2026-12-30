# Istruzioni

Le schermate sono prese dalla pagina vera, collegata a una testa simulata.

**Prima di cominciare:** fai le prime prove senza macchina montata e resta vicino alla testa. Il joystick non conosce i fine corsa: fermati prima.

1. [Collegarsi](#1-collegarsi)
2. [Controllare le direzioni](#2-controllare-le-direzioni)
3. [Tarare i gradi e segnare lo zero](#3-tarare-i-gradi-e-segnare-lo-zero)
4. [Impostare obiettivo e tempi](#4-impostare-obiettivo-e-tempi)
5. [Scegliere l'area e scattare](#5-scegliere-larea-e-scattare)
6. [Rifare gli scatti venuti male](#6-rifare-gli-scatti-venuti-male)
7. [Panoramica e sferica](#7-panoramica-e-sferica)
8. [Aggiornare senza cavo](#8-aggiornare-senza-cavo)
9. [Se qualcosa non va](#9-se-qualcosa-non-va)

Per montaggio e primo caricamento vedi il [README](../README.md).

## 1. Collegarsi

1. Spegni il telecomando originale e accendi la testa.
2. Collega il telefono alla rete Wi-Fi dell'ESP32. Nome e password sono in `src/impostazioni.h`.
3. Se il telefono avvisa che manca Internet, scegli di restare connesso.
4. Apri `http://192.168.4.1`. In alto a destra deve comparire **Testa collegata**.

<img src="schermate/01-area.png" width="300" alt="Pagina principale: mappa degli scatti, joystick e pulsanti per segnare l'area">

In alto c'è la mappa: ogni riquadro è uno scatto, quello bianco è ciò che la macchina inquadra adesso.

## 2. Controllare le direzioni

Apri la scheda **Testa**, sezione **Direzioni**. Mettiti dietro la macchina e prova le frecce.

- Se → muove in verticale, premi **Scambia orizzontale e verticale**.
- Se una freccia va dalla parte opposta, premi l'**Inverti** corrispondente.

<img src="schermate/02-direzioni.png" width="300" alt="Sezione Direzioni con i pulsanti per scambiare e invertire gli assi">

La scelta resta in memoria.

## 3. Tarare i gradi e segnare lo zero

La taratura va fatta una volta sola.

**Orizzontale**
1. Fai un segno a cavallo tra base e testa.
2. Premi **Inizio giro**, poi **Gira**.
3. Quando i segni combaciano di nuovo, dopo un giro completo, premi **Fine giro**.

**Verticale**
1. Appoggia il telefono sulla testa e apri la livella. Se è lo stesso telefono con cui comandi, annota l'angolo e torna alla pagina.
2. Premi **Inizio** e inclina con il joystick di almeno 20°.
3. Rileggi la livella, scrivi di quanti gradi si è inclinata e premi **Fine**.

<img src="schermate/03-taratura.png" width="300" alt="Sezione di taratura orizzontale e verticale">

**Zero:** metti la testa in bolla, puntata al centro della scena, e premi **Segna qui lo zero**. Ripetilo ogni volta che riaccendi la testa.

## 4. Impostare obiettivo e tempi

<img src="schermate/04-obiettivo.png" width="300" alt="Scheda Obiettivo"> <img src="schermate/05-tempi.png" width="300" alt="Scheda Tempi">

**Obiettivo:** focale, sensore, orientamento della macchina, distanza e sovrapposizione. Da questi valori la pagina calcola la griglia. Puoi salvare la combinazione come preset.

**Tempi:**
- **Attesa dopo il movimento:** aumentala se le foto sono mosse.
- **Ricarica del flash:** pausa minima tra due scatti.
- **Tempo di posa:** per pose lunghe, così la testa non riparte prima della fine.
- **Scatti per posizione:** 3 o 5 per l'HDR, con il bracketing impostato sulla macchina.

## 5. Scegliere l'area e scattare

1. Con il joystick inquadra l'angolo in alto a sinistra e premi **Segna A**.
2. Inquadra quello in basso a destra e premi **Segna B**.
3. Metti la macchina in manuale: esposizione, fuoco e bilanciamento del bianco fissi.
4. Premi **Scatto di prova** e controlla che la macchina scatti.
5. Premi **Avvia**.

<img src="schermate/06-sequenza.png" width="300" alt="Sequenza in corso, con gli scatti fatti colorati">

I riquadri si colorano man mano. La sequenza gira sull'ESP32: puoi chiudere la pagina, e riaprendola la ritrovi. Se la testa non risponde più, va in pausa da sola.

## 6. Rifare gli scatti venuti male

A fine sequenza tocca i riquadri da rifare: diventano rossi. Poi premi **Rifai**.

<img src="schermate/07-rifai.png" width="300" alt="Due scatti segnati in rosso da rifare">

Se cambi modalità o impostazioni della griglia, i riquadri fatti si azzerano.

## 7. Panoramica e sferica

<img src="schermate/09-panoramica.png" width="300" alt="Modalità Panoramica"> <img src="schermate/10-sferica.png" width="300" alt="Modalità Sferica">

**Panoramica:** punta la testa al centro della scena, premi **Usa questa direzione come centro**, poi scegli ampiezza e file in altezza. Con 360° fa il giro completo: attento ai cavi.

**Sferica:** la pagina limita l'inclinazione a 25° in su e in giù. In arancione vedi le zone che restano scoperte, da completare con scatti a mano. Con soggetti vicini serve una staffa che faccia ruotare la macchina attorno al punto nodale.

## 8. Aggiornare senza cavo

1. Compila con `pio run`. Il file è `.pio/build/nodemcu-32s/firmware.bin`.
2. Copialo sul telefono, oppure collega il computer alla rete dell'ESP32.
3. Nella scheda **Testa**, in fondo, scegli il file e premi **Carica aggiornamento**.
4. Dopo il riavvio ricollegati e ricarica la pagina. Taratura e direzioni restano.

<img src="schermate/08-aggiornamento.png" width="300" alt="Sezione per caricare l'aggiornamento">

## 9. Se qualcosa non va

| Cosa vedi | Cosa controllare |
|---|---|
| **Radio assente** | Cavetti e alimentazione dei due moduli |
| **Cerco la testa…** | Testa accesa, telecomando originale spento, indirizzo giusto in `src/impostazioni.h` |
| **Wi-Fi assente** | Il telefono è passato a un'altra rete |
| La testa si ferma con un messaggio di blocco | Fine corsa, oppure qualcosa che la trattiene |
| Movimenti a scatti | Allontana le due radio tra loro, a 20 cm o più, e tieni vicina la testa |
| La griglia non corrisponde alla scena | Rifai la taratura e controlla focale e sensore |
