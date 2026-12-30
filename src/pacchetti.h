// Decodifica dei pacchetti nRF24 "ESB": indirizzo (5 byte), testata (9 bit), dati, CRC a 16 bit.
#pragma once
#include <stdint.h>
#include <string.h>

struct Pacchetto {
  bool ok;
  uint8_t n;         // byte di dati, 0 = conferma vuota
  uint8_t campo;     // campo lunghezza della testata
  uint8_t dati[16];
};

static inline uint8_t leggiBit(const uint8_t *b, int i) { return (b[i >> 3] >> (7 - (i & 7))) & 1; }

static uint32_t leggiBits(const uint8_t *b, int da, int n) {
  uint32_t v = 0;
  while (n--) v = v << 1 | leggiBit(b, da++);
  return v;
}

static uint16_t crcPasso(uint16_t crc, uint8_t bit) {
  uint8_t x = bit ^ (crc >> 15);
  crc <<= 1;
  return x ? crc ^ 0x1021 : crc;
}

// b = bit grezzi ricevuti subito dopo l'indirizzo; aria = indirizzo nell'ordine in cui viaggia
static Pacchetto decodifica(const uint8_t *b, int byteTot, const uint8_t *aria) {
  Pacchetto p;
  memset(&p, 0, sizeof p);
  uint16_t crc = 0xFFFF;
  for (int i = 0; i < 40; i++) crc = crcPasso(crc, leggiBit(aria, i));
  for (int i = 0; i + 16 <= byteTot * 8; i++) {
    if (i >= 9 && (i - 9) % 8 == 0 && crc == leggiBits(b, i, 16)) {
      p.ok = true;
      p.n = (i - 9) / 8;
      p.campo = leggiBits(b, 0, 6);
      for (int k = 0; k < p.n; k++) p.dati[k] = leggiBits(b, 9 + k * 8, 8);
      return p;
    }
    crc = crcPasso(crc, leggiBit(b, i));
  }
  return p;
}

// Stato della testa: secondo byte 0x37, poi velocita', angolo orizzontale e verticale a 24 bit
static bool angoli(const uint8_t *p, int n, float &az, float &el) {
  if (n < 10 || p[1] != 0x37) return false;
  az = (p[4] | (uint32_t)p[5] << 8 | (uint32_t)p[6] << 16) * 360.0f / 262144;
  el = (p[7] | (uint32_t)p[8] << 8 | (uint32_t)p[9] << 16) * 360.0f / 262144;
  return true;
}
