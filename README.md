# ESP32 DAPNET Transmitter • OK5TVR

Samostatný vysílač pro DAPNET. ESP32 přijímá zprávy přes Wi-Fi z uzlu DAPNET (TCP 43434), kóduje POCSAG 1200 bit/s a řídí SX1278 v režimu FSK na 439,9875 MHz. Nahrazuje funkci POCSAG v Pi-Star/MMDVM. DMR ani další digitální režimy nepodporuje.

**Experimentální firmware.** Před provozem ověř frekvenci, zdvih, polaritu a příjem na pageru. Výchozí režim MON nevysílá.

## Hardware

TTGO LoRa32 V2.1 s rádiem pro 433 MHz a anténou pro 70 cm. Zkontroluj revizi desky. Varianta 868/915 MHz není vhodná.

| Signál | GPIO |
|---|---|
| SCK / MISO / MOSI | 5 / 19 / 27 |
| NSS / RESET | 18 / 23 |
| OLED SSD1306 128×64, adresa 0x3C, SDA / SCL | 21 / 22 |

DIO není potřeba. Firmware doplňuje FIFO přes SPI. Výchozí výkon je nastaven na 5 dBm, zdvih přibližně ±4,5 kHz.

## Zprovoznění ve VS Code

1. Nainstaluj rozšíření PlatformIO IDE. Otevři kořen klonovaného projektu.
2. Zkopíruj `src/config.example.h` do `src/dapnet_config.h`. V PowerShellu použij `Copy-Item src/config.example.h src/dapnet_config.h`.
3. Vyplň WIFI_NAME a WIFI_PASS pro 2,4 GHz, SERVER_NAME jako adresu uzlu ze stávající konfigurace DAPNET Gateway bez portu, TX_CALL a AUTH_KEY z registrace vysílače. Nepoužívej heslo webového účtu. Konfigurace je ignorována Gitem. Nesdílej ani sestavenou binárku s klíčem. Protokol přenáší údaje nešifrovaně.
4. V Pi-Star vypni POCSAG a odpoj původní DAPNET Gateway před přihlášením stejnou značkou. Ostatní režimy mohou zůstat aktivní. I MON potvrzuje zprávy serveru a zahazuje je.
5. Připoj anténu nebo vhodnou umělou zátěž. V terminálu PlatformIO spusť `pio run -e ttgo -t upload` a poté `pio device monitor -b 115200`.
6. Počkej na ONLINE, NTP:OK a RF:OK. Sloty dodává server. Pro 048C je hexadecimální maska 1111. Ověř růst RX. Při CONFIG chybí údaje, při LOGIN se čeká na přidělení slotů.
7. Pro vysílání změň ENABLE_TX na true a znovu nahraj firmware. Pošli krátkou testovací zprávu na svůj RIC do skupiny zahrnující vysílač. TX počítá dokončené rámce rádia, doručení ověř na pageru. OFFSET_HZ uprav podle měření, INVERT_BITS určuje polaritu FSK.

## Omezení a testy

Fronta má 48 míst, platnost zprávy 120 sekund. Při odpojení se vyprázdní. Po hodině bez synchronizace NTP se nové vysílání blokuje. Každá zpráva dostává vlastní preambuli a musí se vejít do jednoho slotu. Podporován je sedmibitový text a číselné zprávy do 240 znaků. Drop zahrnuje i nepodporované zprávy. Po chybě vysílání restartuj desku po kontrole rádia.

Test kodéru a plánovače na PC spustíš příkazem `g++ -std=c++11 tests/test.cpp -o pager-test && ./pager-test`.

[Protokol DAPNET](https://hampager.de/dokuwiki/doku.php?id=dapnetprotocol)
