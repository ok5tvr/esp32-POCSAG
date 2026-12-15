# ESP32 DAPNET Transmitter • OK5TVR

Samostatný vysílač pro DAPNET. ESP32 přijímá zprávy přes Wi-Fi z uzlu DAPNET (TCP 43434), kóduje POCSAG 1200 bit/s a řídí SX1278 v režimu FSK s výchozím kmitočtem 439,9875 MHz. Nahrazuje funkci POCSAG v Pi-Star/MMDVM. DMR ani další digitální režimy nepodporuje.

**Experimentální firmware.** Před provozem ověř frekvenci, zdvih, polaritu a příjem na pageru. Výchozí režim MON nevysílá.

<table>
  <tr>
    <td width="49%" align="center">
      <a href="docs/images/ttgo.jpg"><img src="docs/images/ttgo.jpg" width="100%" alt="Vysílač LILYGO TTGO LoRa32 s anténou a OLED při připojování k Wi-Fi"></a><br>
      <a href="docs/images/dashboard.jpg"><img src="docs/images/dashboard.jpg" width="100%" alt="Webový přehled stanice OK5TVR s přidělenými sloty 048C"></a>
    </td>
    <td width="51%" align="center">
      <a href="docs/images/quansheng.jpg"><img src="docs/images/quansheng.jpg" width="100%" alt="Quansheng s přijatou testovací zprávou od OK5TVR na 439,9875 MHz"></a>
    </td>
  </tr>
  <tr>
    <td align="center">Vysílač TTGO LoRa32 a přehled DAPNET</td>
    <td align="center">Příjem testovací zprávy na Quanshengu</td>
  </tr>
</table>

**Historie zpráv** · Webové rozhraní v0.2.5

[![Historie zpráv DAPNET s časem UTC, adresami RIC a stavem vysílání](docs/images/history.png)](docs/images/history.png)

## Hardware

TTGO LoRa32 V2.1 s rádiem pro 433 MHz a anténou pro 70 cm. Zkontroluj revizi desky. Varianta 868/915 MHz není vhodná.

| Signál | GPIO |
|---|---|
| SCK / MISO / MOSI | 5 / 19 / 27 |
| NSS / RESET | 18 / 23 |
| OLED SSD1306 128×64, adresa 0x3C, SDA / SCL | 21 / 22 |

DIO není potřeba. Firmware doplňuje FIFO přes SPI. Výchozí výkon je nastaven na 5 dBm, zdvih přibližně ±4,5 kHz.

## První spuštění • v0.4.0

1. Připoj anténu nebo vhodnou umělou zátěž. Při náhradě Pi-Star nejprve odpoj původní DAPNET Gateway. I režim MON potvrzuje zprávy serveru, aniž by je vysílal.
2. Ve VS Code otevři projekt s PlatformIO IDE. V terminálu PlatformIO spusť `git pull --ff-only` a `pio run -e ttgo -t upload`. Přechod z 0.1.0 vyžaduje USB.
3. Bez konfigurace ESP32 vytvoří síť **DAPNET-…**. OLED ukáže SSID, adresu a náhodné heslo pro připojení. Zůstaň připojen i bez internetu. Otevři [http://192.168.4.1](http://192.168.4.1). Přihlas se jako **admin** stejným heslem. V tomto režimu je DAPNET odpojený.
4. V Nastavení zadej domácí Wi-Fi 2,4 GHz, adresu uzlu ze svého Pi-Star bez portu, značku a AuthKey vysílače. Vlastní RIC pageru zadávej desítkově, 0 zakáže test. Pro první kontrolu ponech vysílání vypnuté. Uložení vyvolá restart.
5. Připoj se zpět k domácí síti. Otevři [http://dapnet.local](http://dapnet.local) nebo IP ze druhého řádku OLED. Při problémech s mDNS použij IP. Sériový monitor má rychlost 115200 Bd.
6. Zkontroluj ONLINE, NTP OK, SX1278 OK a přidělené sloty. V Nastavení povol vysílání, ulož a po restartu použij Servis → Test na vlastní RIC. Zpráva prochází běžnou frontou a vysílá se jen v přiděleném slotu. TX značí dokončení rámce rádiem, doručení ověř na pageru.

## OLED a BOOT (GPIO0)

| Stisk za provozu, potom uvolnit | Funkce |
|---|---|
| Krátký | Probudí displej s IP adresou, značkou, režimem, stavem spojení, NTP, rádia, fronty a počítadly RX/TX |
| 2 až méně než 6 sekund | Zobrazí heslo uživatele admin |
| 6 sekund nebo déle | Přímé zapnutí konfiguračního hotspotu bez smazání uložených údajů |

Nedrž BOOT při zapínání desky. Pokud na tvé revizi tlačítko chybí, lze připojit momentové tlačítko mezi GPIO0 a GND. Bez OLED použij příkaz `SHOW` přes USB. RESET/EN vždy restartuje desku.

První minutu OLED zobrazuje stavové informace. Další tři minuty po ztlumeném displeji plave rybka `><(((º>`, která u okrajů mění směr. Po čtyřech minutách od probuzení se OLED vypne. Krátký stisk BOOT nebo volba **Servis → Probudit OLED** spustí cyklus znovu. Příkaz `SHOW` zobrazí heslo na jednu minutu. Přijaté zprávy časovač neobnovují. Rádio i stavová LED pracují dál.

## Správa a soukromí

- Přehled se aktualizuje přibližně po 1,2 s. Krátký TX může mezi aktualizacemi uniknout, výsledek najdeš v historii. Zelená označuje přidělené sloty, oranžový rámeček aktuální slot při platném NTP.
- Historie obsahuje až 100 zpráv v RAM. Text se načítá na vyžádání. Servis ukazuje 24 posledních událostí. Restart historii vymaže.
- Webová nastavení v NVS mají přednost před volitelným `src/dapnet_config.h` podle `src/config.example.h`. Prázdné pole hesla Wi-Fi nebo AuthKey ponechá uloženou hodnotu. Pokud už je Wi-Fi nastavena v hlavičce, zařízení může rovnou přejít do domácí sítě.
- Web používá HTTP Basic bez TLS. Používej pouze důvěryhodnou místní síť, nevystavuj port 80 internetu. Přístup k USB nebo k tlačítku a OLED umožňuje zjistit heslo. Binární soubory s vloženými klíči nesdílej.
- Pro OTA vypni vysílání, ulož a po restartu v Servisu nahraj důvěryhodný soubor `.pio/build/ttgo/firmware.bin` pro stejnou desku. Nepřerušuj napájení. Poté znovu ověř nastavení a povol TX.

## Omezení a testy

Fronta má 48 míst, platnost zprávy 120 sekund. Při odpojení se vyprázdní. Po hodině bez synchronizace NTP se nové vysílání blokuje. Každá zpráva dostává vlastní preambuli a musí se vejít do jednoho slotu. Podporován je sedmibitový text a číselné zprávy do 240 znaků. Drop zahrnuje i nepodporované zprávy. Po chybě vysílání restartuj desku po kontrole rádia.

Test kodéru a plánovače na PC spustíš příkazem `g++ -std=c++11 tests/test.cpp -o pager-test && ./pager-test`.

[Protokol DAPNET](https://hampager.de/dokuwiki/doku.php?id=dapnetprotocol)

## Stavová LED • GPIO25

Vestavěná uživatelská LED pracuje i při vypnutém OLED. Signalizace využívá úlohu tlačítka a nevkládá prodlevy do obsluhy rádia.

| Signál | Význam |
|---|---|
| Krátký záblesk každé 2 s | DAPNET přidělil sloty, čas je synchronizovaný a rádio připravené. Platí pro MON i TX. |
| Souvislé světlo po dobu odesílání rámce | Probíhá pokus o vysílání. Výsledek najdeš v historii. |
| Delší bliknutí každou sekundu | Čekání na připojení, sloty nebo synchronizaci času |
| Dvojblik každé 2 s | Konfigurační hotspot |
| Rychlé pravidelné blikání 4× za sekundu | Chyba rádia, má přednost před stavem sítě |

Výchozí polarita je aktivní HIGH. Pokud LED na tvé revizi svítí obráceně, do sekce `[env:ttgo]` v `platformio.ini` přidej `build_flags = -DDAPNET_LED_ACTIVE_LOW=1` a firmware znovu sestav. Kontrolky napájení a nabíjení firmware neovládá.

## Wi-Fi bez IP adresy

Po krátkém stisku BOOT ukáže OLED při potížích název sítě (prvních 20 znaků), zdroj konfigurace a poslední chybu. Sériový monitor 115200 Bd uvádí i celý název sítě. Heslo domácí Wi-Fi se nevypisuje.

- **WiFi / NVS** znamená uložené nastavení z webu. Přepsání hlavičky v projektu ho nezmění.
- **SSID not found (201)** — ověř přesný název, dosah a dostupnost 2,4GHz sítě.
- **Check key/WPA** — zkontroluj heslo, zabezpečení a kvalitu signálu. Hláška sama nepotvrzuje chybné heslo.
- **Waiting DHCP** — zařízení se připojilo k přístupovému bodu a čeká na přidělení IP adresy. Ověř DHCP na routeru.

Pokus se opakuje po 15 sekundách, při čekání na DHCP po 45 sekundách od zahájení pokusu. Pro opravu podrž BOOT za provozu alespoň 6 sekund a uvolni. Připoj se k hotspotu podle OLED, otevři http://192.168.4.1 a použij volbu **Uložit jen Wi-Fi a restartovat**. Ostatní uložené hodnoty včetně režimu TX zůstanou beze změny. Prázdné pole hesla zachová staré heslo, při opravě ho proto zadej znovu.

### Obnova od verze 0.2.3

Po 60 sekundách bez IP se zapne chráněná síť DAPNET-… s heslem na OLED. Automatické pokusy o připojení pokračují, ale po dobu připojení klienta k hotspotu se nové pokusy odloží. Po návratu domácí sítě a odpojení klientů se záchranný hotspot vypne. Pro novou síť zadej heslo nebo výslovně vyber otevřenou síť.

**RESET/EN** restartuje procesor, zachová nastavení. **BOOT** podrž za provozu alespoň 6 s a pusť. Zapne se samostatný hotspot bez restartu a bez mazání. Zpět se vrátíš uložením nebo restartem.

Přes datový USB kabel otevři sériový terminál na 115200 Bd. Pošli jeden příkaz zakončený Enter (CR nebo LF).

| Příkaz | Účinek |
|---|---|
| `SHOW` (0.2.4+) | Zobrazí heslo správce na OLED. Od 0.2.5 jej jednorázově vypíše také přes USB spolu s dostupnými adresami. Výpis nesdílej. Wi-Fi zůstává připojená. |
| `AP` | Zapne konfigurační hotspot, zastaví DAPNET do restartu. |
| `RESTART` | Restart bez mazání nastavení. |
| `WIFI RESET` | Vymaže jen SSID a heslo domácí sítě v konfiguraci projektu, uloží ji a restartuje do hotspotu. Účet DAPNET, režim TX a heslo administrátora zůstávají. |

Po resetu mají prázdné údaje Wi-Fi v NVS přednost před hlavičkou. Připoj se k hotspotu a nastav domácí síť přes web. Při aktivním OTA se příkazy ignorují.

## Filtry vysílání

V Nastavení otevři Filtry vysílání (TX). Použij **Uložit jen filtry a restartovat**. Filtry mají samostatný záznam v NVS. Nejprve ulož případné změny Wi-Fi či DAPNETu, protože oba formuláře restartují zařízení. Výchozí seznamy jsou prázdné. Tlačítko ukázkových RIC vloží `0000008,0000200,0000208,0000216,0000224,0002504,0004512`. Blokace RIC 2504 potlačí i časové zprávy pro Skyper.

1. **RIC** blokuje adresy uvedené desítkově v rozsahu 0–2097151. Úvodní nuly se ignorují.
2. **BLOCK** blokuje zprávu při shodě s libovolným zakázaným vzorem. Například `^NAGIOS.*$` blokuje zprávy začínající NAGIOS.
3. **ALLOW** vyžaduje shodu se všemi povolenými vzory. Pro alternativy použij jeden řádek, například `^(G|M|2).+$`.

Vzor porovnává celou zprávu včetně mezer a rozlišuje velikost písmen. Pro hledání uvnitř použij `.*TEST.*`. Prázdné řádky a řádky začínající # jsou vynechány. Každé pole má limit 512 bajtů. Podporována je podmnožina regulárních výrazů pro ASCII s tečkou, třídami `[0-9]`, `[^A-Z]`, skupinami, alternativami, `*`, `+`, `?`, kotvami na okrajích a zpětným lomítkem pro speciální znaky. Použij nejvýše 8 úrovní skupin a 192 stavů na výraz. Zápisy jako `\d`, `{2,4}` nebo lookahead nejsou podporovány. Neplatné filtry se neuloží.

V TX se zprávy kontrolují před vložením do fronty. Filtrované síťové zprávy se počítají zvlášť a v historii nesou důvod RIC, BLOCK nebo ALLOW. Test ze Servisu respektuje stejné filtry. Režim MON dál zobrazuje všechny přijaté platné zprávy.

## Změna kmitočtu

V Nastavení zadej **Kmitočet POCSAG (MHz)**, například `439,9875` nebo `439.9875`. Korekce v Hz se přičítá samostatně. Pole ukazuje výslednou požadovanou hodnotu před zaokrouhlením na krok syntetizátoru. Firmware přijímá kmitočty od 430 MHz do méně než 440 MHz včetně kontroly korekce. Použij kmitočet koordinovaný pro svůj vysílač. Klikni na **Uložit a restartovat**. Při aktualizaci ze starší verze zůstane původní kmitočet i korekce.

## Časové sloty pro vysílání

V Nastavení je výchozí automatický režim. Po jeho vypnutí vyber na tlačítkách 0–F sloty, které chceš používat, a klikni na **Uložit a restartovat**. Náhled ukazuje průnik výběru s aktuálním přídělem. Při přídělu 048C a výběru 08 se vysílá jen ve slotech 0 a 8.

Při každé změně přídělu se výběr vyhodnotí znovu. Bez společného slotu zůstává síť připojená, vysílání se zablokuje a nové zprávy v režimu TX dostanou stav NO SLOT. Omezení platí také pro servisní test. Méně slotů může prodloužit čekání ve frontě.

## Statistiky a služby • v0.4.0

**Statistiky** ukazují provoz od posledního startu v klouzavém okně 96 čtvrthodin (aktuální interval a 95 předchozích). Hodinové sloupce sdružují vždy čtyři intervaly od startu. Graf slotů ukazuje odhad sekund na základě délky úspěšných rámců včetně preambule, bez měření RF. RX zahrnuje platné stránky ze sítě, TX i místní vysílání. Ztráty zahrnují zahozené platné stránky a chyby TX. Sleduje se 32 aktivních RIC, další jsou sloučené pod Ostatní. Restart statistiky v RAM vynuluje.

Historie odhaduje typ podle RIC a textu. RIC 8 je identifikace, 2504 a prefixy XTIME= či YYYYMMDDHHMMSS značí čas. RIC 1004 nebo prefix DX de označí DX Cluster. Osobní znamená shodu s nastaveným vlastním RIC. Zbytek je označen jako Ostatní. Lokální zprávy, počasí a alarm mají vlastní štítek.

### Vlastní pager a Home Assistant

1. V Nastavení zadej vlastní RIC, povol TX a ověř přidělení slotů a NTP. Ve Službách můžeš poslat vlastní zprávu na pager bez odeslání do DAPNET Core. Používají se stejná omezení slotů a filtry jako pro síťové zprávy.
2. Ve Službách zapni Home Assistant / REST, ulož a po restartu zobraz nezávislý klíč X-Pager-Key. Lze jej vyměnit. Místní HTTP používej jen v důvěryhodné síti. Do vysílání nevkládej citlivá data, zprávy lze přijímat veřejně.
3. Do secrets.yaml v Home Assistantu přidej následující hodnoty s vlastní IP a klíčem.

```yaml
pager_url: "http://192.168.1.120/integration"
pager_key: "DOPLN_KLIC_ZE_SLUZEB"
```

4. Ulož [balíček](integrations/home_assistant.yaml) jako packages/dapnet.yaml. Pokud balíčky dosud nepoužíváš, pod stávající položku homeassistant v configuration.yaml doplň `packages: !include_dir_named packages`. Nahraď entity teploty, vlhkosti a tlaku (°C, %, hPa) a binary_sensor.nas_online svými názvy. Zkontroluj konfiguraci a restartuj HA. Ověř vygenerovaný název binary_sensor.dapnet_tx_ready.
5. Počasí se obnoví každých 15 minut, na pager jde v celou hodinu. NAS vyvolá alarm po dvou minutách ve stavu off a informaci při návratu do on. Při výpadku ESP32 či spojení s DAPNETem nelze zaručit přenos. HA má proto také vlastní trvalé oznámení.

GET /integration vrací stav. POST /integration přijímá application/x-www-form-urlencoded s poli kind (local, weather, alert) a text (1–120 tisknutelných ASCII znaků), volitelně display=1 bez vysílání. Obě metody vyžadují hlavičku X-Pager-Key. Limit je jedna přijatá místní stránka za 10 s. HTTP 202 značí přijetí do fronty, 409 nepřipravený vysílač, 422 filtr a 429 časový limit. Příklad akce HA po instalaci balíčku:

```yaml
action: rest_command.dapnet_local
data:
  kind: local
  message: "OK5TVR test"
```

### Skupiny DAPNET

Přidělené skupiny se nezjišťují z časových slotů. Volitelný [skript Python 3](integrations/groups.py) využívá [detail vysílače](https://dapnet-core.github.io/api-docs/) GET /transmitters/{id} s polem groups nebo transmitterGroupNames. Na počítači ve stejné LAN nastav proměnné prostředí DAPNET_API (základ HTTPS API bez /transmitters), DAPNET_CALL (např. ok5tvr), PAGER_URL a PAGER_KEY jako pro HA. Pro Basic autentizaci přidej DAPNET_USER a DAPNET_PASSWORD uživatelského účtu. AuthKey vysílače sem nepatří. Spusť `python3 integrations/groups.py` např. každou hodinu. API se liší podle uzlu. Bez dostupných dat zůstane přehled prázdný, u poslední aktualizace se zobrazuje stáří. ESP32 ukládá seznam do restartu v RAM.

### Maják APRS-IS

Ve Službách zadej vlastní značku s volným SSID 1–15, APRS-IS passcode, polohu ve stupních (sever a východ kladně) a interval 10–120 minut. Výchozí interval je 30 minut. Zapnutí a uložení zveřejní polohu. Použij jen údaje určené ke zveřejnění. Při změně značky vysílače nejprve maják vypni.

Výchozí stav je vypnuto. Při připraveném DAPNET TX a ověřeném přihlášení do rotate.aprs2.net na TCP 14580 odešle stanice poziční paket se symbolem /], textem DAPNET POCSAG 1200 a nominálním kmitočtem v MHz bez kalibrační korekce. Maják nepoužívá rádiový modul SX1278. Stav Sent potvrzuje zápis na TCP spojení. APRS-IS i připojení DAPNET jsou nešifrované. [Připojení k APRS-IS](https://www.aprs-is.net/connecting.aspx).
