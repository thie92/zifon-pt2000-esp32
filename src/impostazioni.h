// Tutto quello che cambia da una testa all'altra
#pragma once
#include <stdint.h>

// Indirizzo radio della testa: trovalo con strumenti/trova-testa
const uint8_t ARIA[5] = {0x15, 0x66, 0x1F, 0x26, 0x6A};
const uint8_t CANALE_TESTA = 24;  // 24 = 2,424 GHz. Se non risponde, il programma cerca sugli altri

// Rete creata dall'ESP32. Cambia la password: almeno 8 caratteri
const char *const RETE = "Zifon-Gigapixel", *const PASSWORD = "gigapixel";
const int CANALE_WIFI = 11;       // lontano dal canale della testa
