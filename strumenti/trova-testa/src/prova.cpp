/* PROVA DI RICONOSCIMENTO - testa Zifon PT2000
   ESP32 NodeMCU-32S (38 pin) con due moduli nRF24L01+ su adattatore a 3,3 V.

   Protocollo di partenza: https://github.com/jdesbonnet/zifon_pt5000 (Joe Desbonnet, Apache-2.0),
   ricavato dalla PT5000. Che valga anche per la PT2000 e' proprio cio' che questa prova verifica.
   Non servono librerie aggiuntive. Monitor seriale: 115200 baud.

   All'accensione         controlla i moduli e chiede "ci sei?" alla testa. Non la muove.
   BOOT breve  (o a)      ascolta il tuo telecomando originale per 60 secondi
   BOOT 3 secondi (o m)   piccolo movimento, da fare SENZA macchina montata
   Lettera r              ripete la prova iniziale                                              */
#include <Arduino.h>
#include <SPI.h>
#include "analisi.h"

// Radio A: trasmette                        Radio B: ascolta
const int A_CE = 16, A_CSN = 17, A_SCK = 18, A_MISO = 19, A_MOSI = 22;
const int B_CE = 25, B_CSN = 26, B_SCK = 14, B_MISO = 27, B_MOSI = 13;
const int TASTO = 0;  // pulsante BOOT

const uint8_t IND[5] = {0x52, 0x56, 0x0C, 0x07, 0x02};  // indirizzo della PT5000, byte meno significativo per primo
const uint8_t CANALE = 80;                              // 2,480 GHz

// Registri del chip nRF24L01+
const uint8_t CONFIG = 0x00, EN_AA = 0x01, EN_RXADDR = 0x02, SETUP_AW = 0x03, SETUP_RETR = 0x04, RF_CH = 0x05, RF_SETUP = 0x06,
              STATO = 0x07, RX_P0 = 0x0A, RX_P1 = 0x0B, TX_ADDR = 0x10, RX_PW0 = 0x11, RX_PW1 = 0x12, FIFO = 0x17, DYNPD = 0x1C, FEATURE = 0x1D;
const uint8_t V1M = 0x00, V2M = 0x08, V250 = 0x20, POT = 0x04;  // POT = -6 dBm: con meno l'autore vedeva movimenti a scatti

struct Radio {
  SPIClass *spi;
  int csn, ce;

  void apri() { spi->beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0)); digitalWrite(csn, LOW); }
  void chiudi() { digitalWrite(csn, HIGH); spi->endTransaction(); }
  uint8_t leggi(uint8_t r) { apri(); spi->transfer(r); uint8_t v = spi->transfer(0xFF); chiudi(); return v; }
  void scrivi(uint8_t r, uint8_t v) { apri(); spi->transfer(0x20 | r); spi->transfer(v); chiudi(); }
  void scriviTanti(uint8_t r, const uint8_t *b, int n) { apri(); spi->transfer(0x20 | r); while (n--) spi->transfer(*b++); chiudi(); }
  void comando(uint8_t c) { apri(); spi->transfer(c); chiudi(); }
  void svuota() { comando(0xE1); comando(0xE2); scrivi(STATO, 0x70); }
  bool pronta() { return !(leggi(FIFO) & 1); }
  void ricevi(uint8_t *b, int n) { apri(); spi->transfer(0x61); while (n--) *b++ = spi->transfer(0xFF); chiudi(); scrivi(STATO, 0x40); }

  void base(uint8_t canale, uint8_t velPot) {
    digitalWrite(ce, LOW);
    scrivi(CONFIG, 0x0C);  // spenta, CRC a 2 byte
    scrivi(EN_AA, 0); scrivi(EN_RXADDR, 1); scrivi(SETUP_AW, 3); scrivi(SETUP_RETR, 0x68);
    scrivi(RF_CH, canale); scrivi(RF_SETUP, velPot); scrivi(DYNPD, 0); scrivi(FEATURE, 0);
    scriviTanti(RX_P0, IND, 5); scriviTanti(TX_ADDR, IND, 5); scrivi(RX_PW0, 12);
    svuota();
  }
  void ascolta() { scrivi(CONFIG, leggi(CONFIG) | 3); delay(2); digitalWrite(ce, HIGH); delayMicroseconds(150); }
  void trasmettitore() { scrivi(CONFIG, (leggi(CONFIG) | 2) & ~1); delay(2); }

  // true = pacchetto partito (oppure confermato, se la conferma automatica e' attiva)
  bool invia(const uint8_t *b, int n) {
    apri(); spi->transfer(0xA0); while (n--) spi->transfer(*b++); chiudi();
    digitalWrite(ce, HIGH); delayMicroseconds(15); digitalWrite(ce, LOW);
    uint32_t t = micros();
    uint8_t s = 0;
    while (micros() - t < 30000) { s = leggi(STATO); if (s & 0x30) break; }
    scrivi(STATO, 0x30);
    if (!(s & 0x20)) comando(0xE1);
    return s & 0x20;
  }
};

SPIClass spiA(VSPI), spiB(HSPI);
Radio A = {&spiA, A_CSN, A_CE}, B = {&spiB, B_CSN, B_CE};
bool okA = false, okB = false;

void esa(const uint8_t *b, int n) { while (n--) Serial.printf("%02X ", *b++); }

// Imbusta 10 byte di comando come il progetto originale: 9 bit di testata, poi i dati
void imbusta(const uint8_t *c, uint8_t pid, uint8_t *o) {
  o[0] = (uint8_t)((~10 & 0x3F) << 2) | pid;
  o[1] = c[0] >> 1;
  for (int i = 0; i < 9; i++) o[i + 2] = (uint8_t)(c[i] << 7) | c[i + 1] >> 1;
  o[11] = c[9] << 7;
}

bool angoli(const uint8_t *p, float &az, float &el) {
  if (p[0] != 0x02 || p[1] != 0x37) return false;
  az = (p[4] | p[5] << 8 | (uint32_t)p[6] << 16) * 360.0f / 262144;
  el = (p[7] | p[8] << 8 | (uint32_t)p[9] << 16) * 360.0f / 262144;
  return true;
}

bool controlla(Radio &r, const char *nome) {
  r.scrivi(SETUP_AW, 1); uint8_t a = r.leggi(SETUP_AW);
  r.scrivi(SETUP_AW, 3); uint8_t b = r.leggi(SETUP_AW);
  if (a != 1 || b != 3) {
    Serial.printf("  Radio %s: NON RISPONDE. Controlla cavetti e alimentazione dell'adattatore.\n", nome);
    return false;
  }
  r.scrivi(RF_SETUP, V250);
  bool piu = r.leggi(RF_SETUP) & V250;
  r.scrivi(RF_SETUP, 0);
  Serial.printf("  Radio %s: ok%s\n", nome, piu ? "" : " (sembra un modello senza il +)");
  return true;
}

// Metodo 1: A trasmette e B ascolta, come nel progetto originale. Restituisce le risposte valide.
int metodo1(const uint8_t *cmd, uint32_t durata, bool stampa) {
  A.base(CANALE, V1M | POT); B.base(CANALE, V1M);
  A.trasmettitore(); B.ascolta();
  uint32_t t = millis(), ultima = 0;
  int buone = 0;
  uint8_t pid = 0, o[12], g[12], p[10];
  float az, el;
  while (millis() - t < durata) {
    imbusta(cmd, pid++ & 3, o);
    A.invia(o, 12);
    delayMicroseconds(250);
    for (int k = 0; k < 4 && B.pronta(); k++) {
      B.ricevi(g, 12);
      for (int i = 0; i < 10; i++) p[i] = leggiBits(g, 9 + i * 8, 8);
      if (!angoli(p, az, el)) continue;
      buone++;
      if (stampa && millis() - ultima > 200) { ultima = millis(); Serial.printf("    risposta: orizzontale %.2f, verticale %.2f gradi\n", az, el); }
    }
  }
  digitalWrite(B.ce, LOW);
  return buone;
}

// Metodo 2: una radio sola, con la conferma automatica del chip
int metodo2(bool tutti) {
  static const uint8_t ciSei[11] = {0x02};
  int trovati = 0;
  for (int dpl = 1; dpl >= 0; dpl--)
    for (int n = 10; n <= 11; n++)
      for (int c = tutti ? 0 : CANALE; c <= (tutti ? 125 : CANALE); c++) {
        A.base(c, V1M | POT);
        A.scrivi(EN_AA, 1); A.scrivi(SETUP_RETR, 0x33);
        if (dpl) {
          A.scrivi(FEATURE, 6);
          if (!A.leggi(FEATURE)) { A.apri(); A.spi->transfer(0x50); A.spi->transfer(0x73); A.chiudi(); A.scrivi(FEATURE, 6); }
          A.scrivi(DYNPD, 1);
        }
        A.trasmettitore();
        int si = 0;
        for (int i = 0; i < 4; i++) si += A.invia(ciSei, n);
        if (si < 2) continue;
        trovati++;
        Serial.printf("    CONFERMA sul canale %d (%d byte, lunghezza %s): %d su 4", c, n, dpl ? "variabile" : "fissa", si);
        if (dpl && A.pronta()) {
          uint8_t l = A.leggi(0x60), g[32];
          if (l <= 32) { A.ricevi(g, l); Serial.print(" | risposta: "); esa(g, l); }
        }
        Serial.println();
      }
  return trovati;
}

void iniziale() {
  Serial.println("\n==== PROVA DI RICONOSCIMENTO ZIFON ====\n1) Controllo dei moduli radio");
  okA = controlla(A, "A"); okB = controlla(B, "B");
  if (!okA || !okB) { Serial.println("Mi fermo qui: sistema i collegamenti e premi EN per ripartire."); return; }
  Serial.println("2) Chiedo 'ci sei?' alla testa, che non si muove. Tieni SPENTO il telecomando originale.");
  const uint8_t ciSei[10] = {0x02};
  int m1 = metodo1(ciSei, 4000, true);
  Serial.printf("  Metodo 1: %d risposte\n", m1);
  int m2 = metodo2(false);
  if (!m2) { Serial.println("  Cerco anche sugli altri canali, circa 15 secondi..."); m2 = metodo2(true); }
  Serial.printf("  Metodo 2: %s\n", m2 ? "la testa conferma" : "nessuna conferma");
  Serial.println(m1 || m2 ? "\nESITO: C'E' UNA RISPOSTA. Conserva questo testo: contiene indirizzo e canale."
                          : "\nESITO: nessuna risposta, ma non e' ancora un no.\nAccendi il telecomando originale e premi brevemente BOOT per ascoltarlo.");
}

void telecomando() {
  if (!okA || !okB) { Serial.println("Prima sistema i moduli radio."); return; }
  Serial.println("\n==== ASCOLTO DEL TUO TELECOMANDO (60 secondi) ====\nMuovi il joystick di continuo, a circa mezzo metro dalla radio B.");
  static const uint8_t p0[2] = {0xAA, 0x00}, p1[2] = {0x55, 0x00}, PT5000[5] = {0x02, 0x07, 0x0C, 0x56, 0x52};
  const uint8_t vel[3] = {V1M, V250, V2M};
  const char *nomeVel[3] = {"1 Mbps", "250 kbps", "2 Mbps"};
  uint8_t g[32], visto[5] = {0};
  int conta = 0, stampati = 0, vi = 0, c = CANALE;
  bool noto = false;
  uint32_t t = millis();
  while (millis() - t < 60000) {
    B.base(c, vel[vi]);
    B.scrivi(CONFIG, 0); B.scrivi(SETUP_AW, 0);
    B.scriviTanti(RX_P0, p0, 2); B.scriviTanti(RX_P1, p1, 2);
    B.scrivi(EN_RXADDR, 3); B.scrivi(RX_PW0, 32); B.scrivi(RX_PW1, 32);
    B.svuota(); B.ascolta();
    uint32_t q = millis(), resta = c == CANALE ? 400 : 35;
    while (millis() - q < resta) {
      if (!B.pronta()) { yield(); continue; }
      B.ricevi(g, 32);
      Trovato f = cerca(g, 256);
      if (!f.ok) continue;
      if (memcmp(f.ind, visto, 5)) { memcpy(visto, f.ind, 5); conta = 0; }
      resta = 1500;
      if (++conta < 2) continue;  // lo stesso indirizzo due volte: non e' un caso
      if (!memcmp(f.ind, PT5000, 5)) noto = true;
      if (stampati++ >= 40) continue;
      Serial.printf("  canale %d, %s, %s, indirizzo ", c, nomeVel[vi], f.dubbio ? "ESB?" : f.esb ? "ESB" : "semplice");
      esa(f.ind, 5);
      Serial.printf("| campo %d | %d byte: ", f.lungCampo, f.n);
      esa(f.dati, f.n);
      Serial.println();
    }
    digitalWrite(B.ce, LOW);
    if (++c > 125) { c = 0; vi = (vi + 1) % 3; }
  }
  B.scrivi(SETUP_AW, 3);
  Serial.printf("\nESITO: %s\nConserva questo testo: contiene indirizzo e canale.\n",
                noto ? "stesso indirizzo della PT5000, ottimo."
                : stampati ? "ho sentito una radio di questo tipo con un altro indirizzo. Si puo' lavorarci."
                           : "niente di riconoscibile. Forse la PT2000 usa un'altra radio.");
}

void movimento() {
  if (!okA || !okB) { Serial.println("Prima sistema i moduli radio."); return; }
  Serial.println("\n==== PICCOLO MOVIMENTO ====\nLa testa NON deve avere la macchina montata.\nParto tra 5 secondi: premi EN per annullare.");
  delay(5000);
  const uint8_t destra[10] = {0x02, 0x3F, 8, 8, 1, 0, 0x15, 0, 0, 0}, sinistra[10] = {0x02, 0x3F, 8, 8, 1, 0, 0x17, 0, 0, 0}, ferma[10] = {0x02, 0x33};
  Serial.println("  Un secondo da una parte...");
  int r = metodo1(destra, 1000, true); metodo1(ferma, 100, false); delay(500);
  Serial.println("  ...e un secondo dall'altra.");
  r += metodo1(sinistra, 1000, true); metodo1(ferma, 100, false);
  Serial.printf("ESITO: %d risposte. Dimmi se la testa si e' mossa.\n", r);
}

void setup() {
  Serial.begin(115200);
  pinMode(TASTO, INPUT_PULLUP);
  for (int p : {A_CSN, B_CSN}) { pinMode(p, OUTPUT); digitalWrite(p, HIGH); }
  for (int p : {A_CE, B_CE}) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
  spiA.begin(A_SCK, A_MISO, A_MOSI, -1);
  spiB.begin(B_SCK, B_MISO, B_MOSI, -1);
  delay(1500);
  iniziale();
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'a') telecomando();
    else if (c == 'm') movimento();
    else if (c == 'r') iniziale();
  }
  if (digitalRead(TASTO) == LOW) {
    uint32_t t = millis();
    while (digitalRead(TASTO) == LOW) delay(10);
    t = millis() - t;
    if (t > 3000) movimento();
    else if (t > 40) telecomando();
  }
  delay(10);
}
