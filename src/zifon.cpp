/* COMANDO TESTA ZIFON PT2000 - Vuillermozfoto
   ESP32 NodeMCU-32S (38 pin) con due moduli nRF24L01+. Radio A: MOSI sul pin 22.

   Rete Wi-Fi: Zifon-Gigapixel   password: gigapixel   pagina: http://192.168.4.1
   Comandi radio: https://github.com/jdesbonnet/zifon_pt5000 (Joe Desbonnet, Apache-2.0), verificati sulla PT2000.
   Facoltativo: GPIO32 va alto durante lo scatto, per un cavo scatto con fotoaccoppiatore.                 */
#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <Update.h>
#include "impostazioni.h"
#include "pacchetti.h"
#include "guida.h"
#include "pagina.h"

const int A_CE = 16, A_CSN = 17, A_SCK = 18, A_MISO = 19, A_MOSI = 22;  // radio A, trasmette
const int B_CE = 25, B_CSN = 26, B_SCK = 14, B_MISO = 27, B_MOSI = 13;  // radio B, ascolta
const int CAVO_SCATTO = 32;

const uint8_t IND[5] = {ARIA[4], ARIA[3], ARIA[2], ARIA[1], ARIA[0]}, ID = ARIA[0];  // la radio vuole i byte al contrario
const uint8_t CONFIG = 0x00, EN_AA = 0x01, EN_RXADDR = 0x02, SETUP_AW = 0x03, SETUP_RETR = 0x04, RF_CH = 0x05, RF_SETUP = 0x06,
              STATO_R = 0x07, RX_P0 = 0x0A, TX_ADDR = 0x10, RX_PW0 = 0x11, FIFO = 0x17, DYNPD = 0x1C, FEATURE = 0x1D;
const uint8_t POT = 0x02;

struct Radio {
  SPIClass *spi;
  int csn, ce;
  void apri() { spi->beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0)); digitalWrite(csn, LOW); }
  void chiudi() { digitalWrite(csn, HIGH); spi->endTransaction(); }
  uint8_t leggi(uint8_t r) { apri(); spi->transfer(r); uint8_t v = spi->transfer(0xFF); chiudi(); return v; }
  void scrivi(uint8_t r, uint8_t v) { apri(); spi->transfer(0x20 | r); spi->transfer(v); chiudi(); }
  void scriviTanti(uint8_t r, const uint8_t *b, int n) { apri(); spi->transfer(0x20 | r); while (n--) spi->transfer(*b++); chiudi(); }
  void comando(uint8_t c) { apri(); spi->transfer(c); chiudi(); }
  bool pronta() { return !(leggi(FIFO) & 1); }
  void ricevi(uint8_t *b, int n) { apri(); spi->transfer(0x61); while (n--) *b++ = spi->transfer(0xFF); chiudi(); scrivi(STATO_R, 0x40); }
  bool risponde() { scrivi(SETUP_AW, 1); bool ok = leggi(SETUP_AW) == 1; scrivi(SETUP_AW, 3); return ok && leggi(SETUP_AW) == 3; }
  void base(uint8_t canale) {
    digitalWrite(ce, LOW);
    scrivi(CONFIG, 0x0C); scrivi(EN_RXADDR, 1); scrivi(SETUP_AW, 3); scrivi(RF_CH, canale); scrivi(RF_SETUP, POT);
    scrivi(DYNPD, 0); scrivi(FEATURE, 0); scriviTanti(RX_P0, IND, 5); scriviTanti(TX_ADDR, IND, 5);
    comando(0xE1); comando(0xE2); scrivi(STATO_R, 0x70);
  }
  void ascoltaGrezzo(uint8_t canale) {
    base(canale);
    scrivi(CONFIG, 0); scrivi(EN_AA, 0); scrivi(SETUP_RETR, 0); scrivi(RX_PW0, 16); scrivi(CONFIG, 0x03); delay(2);
    digitalWrite(ce, HIGH); delayMicroseconds(150);
  }
  void trasmettitore(uint8_t canale) { base(canale); scrivi(EN_AA, 1); scrivi(SETUP_RETR, 0x12); scrivi(RX_PW0, 11); scrivi(CONFIG, 0x0E); delay(2); }
  void invia(const uint8_t *b) {
    apri(); spi->transfer(0xA0); for (int i = 0; i < 11; i++) spi->transfer(b[i]); chiudi();
    digitalWrite(ce, HIGH); delayMicroseconds(15); digitalWrite(ce, LOW);
    uint32_t t = micros();
    uint8_t s = 0;
    while (micros() - t < 5000) { s = leggi(STATO_R); if (s & 0x30) break; }
    scrivi(STATO_R, 0x30);
    if (!(s & 0x20)) comando(0xE1);
  }
};

SPIClass spiA(VSPI), spiB(HSPI);
Radio A = {&spiA, A_CSN, A_CE}, B = {&spiB, B_CSN, B_CE};
Preferences memoria;
WebServer server(80);
Guida guida;
SemaphoreHandle_t chiave;  // la guida e' usata sia dalla radio sia dalla pagina
struct Blocca { Blocca() { xSemaphoreTake(chiave, portMAX_DELAY); } ~Blocca() { xSemaphoreGive(chiave); } };

// Posizione in passi del contatore interno, senza salti a fine giro
volatile int32_t passiX = 0, passiY = 0;
int32_t zeroX = 0, zeroY = 0;
float taraX = 262144 / 360.0f, taraY = 262144 / 360.0f;  // passi per grado
bool tarata = false, radioOk = false;
int canale = CANALE_TESTA;
uint32_t ultimoContatto = 0;
String piano;

bool invX = false, invY = false, scambia = false;  // direzioni, scelte dalla pagina
// Da chiamare con la guida bloccata. Angoli e comandi si girano insieme, cosi' la guida resta coerente
void aggiornaAngoli() {
  float a = -(passiX - zeroX) / taraX, e = (passiY - zeroY) / taraY;  // il contatore cala andando a destra
  if (scambia) { float t = a; a = e; e = t; }
  guida.az = invX ? -a : a; guida.el = invY ? -e : e;
}

int32_t senzaSalti(int32_t prima, uint32_t grezzo, bool primo) {
  int32_t g = grezzo;
  if (primo) return g > 131072 && g < 262144 ? g - 262144 : g > 8388608 ? g - 16777216 : g;
  int32_t d = (int32_t)((grezzo - (uint32_t)prima) & 0xFFFFFF);  // differenza sui 24 bit
  if (d > 8388608) d -= 16777216;
  if (abs(d) > 131072 && abs(abs(d) - 262144) < 20000) d += d > 0 ? -262144 : 262144;  // contatore che riparte a ogni giro
  return prima + d;
}

void leggiRisposte() {
  static bool primo = true;
  uint8_t g[16];
  for (int i = 0; i < 4; i++) {
    Pacchetto p;
    p.ok = false;
    if (B.pronta()) { B.ricevi(g, 16); p = decodifica(g, 16, ARIA); }
    else if (A.pronta()) { A.ricevi(p.dati, 11); p.ok = true; p.n = 11; }
    else break;
    if (!p.ok || p.n != 11 || p.dati[0] != ID || p.dati[1] != 0x37) continue;
    int32_t x = senzaSalti(passiX, p.dati[4] | (uint32_t)p.dati[5] << 8 | (uint32_t)p.dati[6] << 16, primo);
    int32_t y = senzaSalti(passiY, p.dati[7] | (uint32_t)p.dati[8] << 8 | (uint32_t)p.dati[9] << 16, primo);
    // un salto impossibile in un istante e' un pacchetto rovinato
    static int strani = 0;
    if (!primo && millis() - ultimoContatto < 500 && (abs(x - passiX) > 6000 || abs(y - passiY) > 6000) && ++strani < 5) continue;
    strani = 0; primo = false;
    passiX = x; passiY = y; ultimoContatto = millis();
    Blocca b;
    aggiornaAngoli();
  }
}

void accendiRadio() {
  A.trasmettitore(canale); B.ascoltaGrezzo(canale);
}

void cercaTesta() {  // un canale alla volta, finche' la testa risponde
  static const uint8_t primi[5] = {CANALE_TESTA, 25, 28, 21, 56};
  static int i = 0;
  static uint32_t t = 0;
  if (millis() - t < 350) return;
  t = millis();
  radioOk = A.risponde() && B.risponde();
  canale = i < 15 ? primi[i % 5] : (i - 15) % 126;
  if (++i > 140) i = 0;
  accendiRadio();
}

// ---- Pagina ----
void rispondi(const char *t = "ok") { server.sendHeader("Cache-Control", "no-store"); server.send(200, "text/plain; charset=utf-8", t); }
float num(const char *n, float x = 0) { return server.hasArg(n) ? server.arg(n).toFloat() : x; }

void paginaStato() {
  char o[520];
  {
    Blocca b;
    snprintf(o, sizeof o, "{\"az\":%.3f,\"el\":%.3f,\"ok\":%d,\"radio\":%d,\"st\":%d,\"k\":%d,\"n\":%d,\"sc\":%d,\"v\":%.3f,\"x\":%ld,\"y\":%ld,\"tx\":%.3f,\"ty\":%.3f,\"tar\":%d,\"ch\":%d,\"ix\":%d,\"iy\":%d,\"sa\":%d,\"mem\":%lu,\"msg\":\"%s\"}",
             guida.az, guida.el, guida.collegata, radioOk, guida.stato, guida.k, guida.n, guida.scattiFatti, guida.v8,
             (long)(scambia ? passiY : passiX), (long)(scambia ? passiX : passiY), scambia ? taraY : taraX, scambia ? taraX : taraY, tarata, canale, invX, invY, scambia, (unsigned long)ESP.getFreeHeap(), guida.msg);
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json; charset=utf-8", o);
}

void avviaServer() {
  server.on("/", []() {
    server.sendHeader("Content-Encoding", "gzip"); server.sendHeader("Cache-Control", "no-cache");
    server.send_P(200, "text/html; charset=utf-8", (const char *)PAGINA, PAGINA_LUNGA);
  });
  server.on("/stato", paginaStato);
  server.on("/joy", []() { { Blocca b; guida.joystick(lroundf(num("x")), lroundf(num("y")), millis()); } rispondi(); });
  server.on("/vai", []() { { Blocca b; guida.vai(num("a"), num("e"), num("v", 8), millis()); } rispondi(); });
  server.on("/ferma", []() { { Blocca b; guida.ferma(); } rispondi(); });
  server.on("/scatta", []() { { Blocca b; guida.scattaProva(millis()); } rispondi(); });
  server.on("/pausa", []() { { Blocca b; guida.pausa(); } rispondi(); });
  server.on("/riprendi", []() { { Blocca b; guida.riprendi(millis()); } rispondi(); });
  server.on("/annulla", []() { { Blocca b; guida.annulla(); } rispondi(); });
  server.on("/piano", []() { rispondi(piano.c_str()); });
  // Corpo: riga 1 = appunti della pagina (JSON), poi il piano degli scatti
  server.on("/avvia", HTTP_POST, []() {
    String corpo = server.arg("plain");
    int a = corpo.indexOf('\n');
    bool ok = false;
    if (a > 0) { Blocca b; ok = guida.leggiPiano(corpo.c_str() + a + 1) && guida.avvia(millis()); }
    if (!ok) { server.send(400, "text/plain", "piano non valido"); return; }
    piano = corpo.substring(0, a);
    rispondi();
  });
  server.on("/zero", []() {
    { Blocca b; if (guida.stato != CORSA && guida.stato != PAUSA) { zeroX = passiX; zeroY = passiY; guida.az = guida.el = 0; } }
    rispondi();
  });
  server.on("/assi", []() {  // /assi?ix=0&iy=0&sa=0
    bool ok = false;
    { Blocca b;
      if (guida.stato != CORSA && guida.stato != PAUSA) {
        ok = true; guida.ferma();
        invX = num("ix") > 0; invY = num("iy") > 0; scambia = num("sa") > 0;
        aggiornaAngoli(); } }
    if (ok) { memoria.putBool("invX", invX); memoria.putBool("invY", invY); memoria.putBool("scambia", scambia); }
    rispondi();
  });
  server.on("/tara", []() {  // passi per grado
    float x = fabsf(num("x")), y = fabsf(num("y"));
    if (scambia) { float t = x; x = y; y = t; }
    { Blocca b;
      if (x > 1 && x < 100000) { taraX = x; memoria.putFloat("taraX", x); }
      if (y > 1 && y < 100000) { taraY = y; memoria.putFloat("taraY", y); }
      tarata = true; memoria.putBool("tarata", true);
      aggiornaAngoli(); }
    rispondi();
  });
  server.on("/aggiorna", HTTP_POST,
    []() { bool ok = !Update.hasError(); server.send(ok ? 200 : 500, "text/plain", ok ? "ok" : "errore"); if (ok) { delay(600); ESP.restart(); } },
    []() {
      HTTPUpload &u = server.upload();
      if (u.status == UPLOAD_FILE_START) { { Blocca b; guida.annulla(); guida.ferma(); } Update.begin(UPDATE_SIZE_UNKNOWN); }
      else if (u.status == UPLOAD_FILE_WRITE) Update.write(u.buf, u.currentSize);
      else if (u.status == UPLOAD_FILE_END) Update.end(true);
      else if (u.status == UPLOAD_FILE_ABORTED) Update.abort();
    });
  server.onNotFound([]() { server.sendHeader("Location", "http://192.168.4.1/"); server.send(302, "text/plain", ""); });
  server.begin();
}

void compitoPagina(void *) {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(RETE, PASSWORD, CANALE_WIFI);
  WiFi.setSleep(false);
  avviaServer();
  Serial.printf("Rete Wi-Fi: %s   password: %s   pagina: http://%s\n", RETE, PASSWORD, WiFi.softAPIP().toString().c_str());
  for (;;) { server.handleClient(); vTaskDelay(2); }
}

void setup() {
  Serial.begin(115200);
  pinMode(CAVO_SCATTO, OUTPUT); digitalWrite(CAVO_SCATTO, LOW);
  for (int p : {A_CSN, B_CSN}) { pinMode(p, OUTPUT); digitalWrite(p, HIGH); }
  for (int p : {A_CE, B_CE}) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
  spiA.begin(A_SCK, A_MISO, A_MOSI, -1); spiB.begin(B_SCK, B_MISO, B_MOSI, -1);
  chiave = xSemaphoreCreateMutex();
  memoria.begin("zifon", false);
  taraX = memoria.getFloat("taraX", taraX); taraY = memoria.getFloat("taraY", taraY); tarata = memoria.getBool("tarata", false);
  invX = memoria.getBool("invX", false); invY = memoria.getBool("invY", false); scambia = memoria.getBool("scambia", false);
  delay(300);
  Serial.println("\n==== COMANDO TESTA ZIFON ====");
  bool a = A.risponde(), b = B.risponde();
  radioOk = a && b;
  Serial.printf("Radio A: %s, radio B: %s\n", a ? "ok" : "NON RISPONDE", b ? "ok" : "NON RISPONDE");
  accendiRadio();
  xTaskCreatePinnedToCore(compitoPagina, "pagina", 10240, nullptr, 1, nullptr, 0);
}

void loop() {  // nucleo 1: solo radio e guida
  static uint32_t ultimoInvio = 0, ultimoMoto = 0, inizioRicerca = 0;
  static bool prima = false;
  uint32_t ms = millis();
  bool collegata = ultimoContatto && ms - ultimoContatto < 700;
  int jx, jy;
  bool sc;
  {
    Blocca b;
    guida.collegata = collegata;
    guida.passo(ms);
    jx = guida.jx; jy = guida.jy; sc = guida.scatto;
    if (invX) jx = -jx;
    if (invY) jy = -jy;
    if (scambia) { int t = jx; jx = jy; jy = t; }
  }
  digitalWrite(CAVO_SCATTO, sc);
  if (collegata != prima) { prima = collegata; Serial.printf("Testa %s (canale %d)\n", collegata ? "collegata" : "non raggiungibile", canale); }
  if (collegata) inizioRicerca = ms;
  else if (ms - inizioRicerca > 2500) cercaTesta();

  if (jx || jy || sc) ultimoMoto = ms;
  // In movimento un comando ogni 2,5 ms, altrimenti basta chiedere la posizione ogni tanto
  uint32_t ogni = ms - ultimoMoto < 400 ? 2500 : 12000;
  if (micros() - ultimoInvio >= ogni) {
    ultimoInvio = micros();
    uint8_t c[11] = {ID, 0, 8, 8, 0, 0, 0, 0, 0, 0, 0};
    if (sc) c[1] = 0x19;
    else if (jx || jy) {
      c[1] = 0x3F; c[4] = abs(jx); c[5] = abs(jy);
      c[6] = jx > 0 ? 0x15 : jx < 0 ? 0x17 : 0;
      c[7] = jy > 0 ? 0x11 : jy < 0 ? 0x13 : 0;
    }
    A.invia(c);
    delayMicroseconds(200);
  }
  leggiRisposte();
  if (ogni > 5000) delay(1);
}
