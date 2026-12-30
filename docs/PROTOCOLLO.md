# Protocollo radio della PT2000

I comandi sono quelli documentati da Joe Desbonnet per la PT5000 in [zifon_pt5000](https://github.com/jdesbonnet/zifon_pt5000). Qui c'è ciò che abbiamo osservato su **una sola** PT2000.

## Radio

| | PT2000 osservata |
|---|---|
| Velocità | 1 Mbps, Enhanced ShockBurst, CRC a 16 bit |
| Canale | 24 (2,424 GHz) |
| Indirizzo, nell'ordine in cui viaggia | `15 66 1F 26 6A` |
| Dati | 11 byte, lunghezza fissa |

Il primo byte dei dati coincide con il primo byte dell'indirizzo (`15`).

## Comandi

| Comando | Byte |
|---|---|
| Riposo, usato anche per chiedere la posizione | `15 00 08 08 00 00 00 00 00 00 00` |
| Joystick | `15 3F 08 08 jxm jym jxd jyd 00 00 00` |
| Scatto | `15 19 08 08 00 00 00 00 00 00 00` |

- `jxm`, `jym`: spinta da 1 a 8
- `jxd`: `15` destra, `17` sinistra; `jyd`: `11` su, `13` giù
- Terzo e quarto byte: velocità. Con `00 00` la testa si muove appena in orizzontale
- Tasti riconosciuti: `2F` A, `31` B, `33` S

## Risposta

`15 37 vx vy a0 a1 a2 e0 e1 e2 bat`

`a` ed `e` sono contatori a 24 bit, byte meno significativo per primo. Sulla PT5000 un giro vale 262144 passi; sulla PT2000 il valore è **da confermare**, perciò la pagina ha una taratura. Andando a destra il contatore orizzontale cala.

## Ancora da capire

- Se un solo comando di scatto produce sempre una sola foto
- Se indirizzo e canale cambiano da una testa all'altra
- Un comando per andare a un angolo preciso: non lo conosciamo, quindi il programma muove il joystick leggendo la posizione
