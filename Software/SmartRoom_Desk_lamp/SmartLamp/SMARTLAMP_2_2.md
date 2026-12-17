# SmartLamp 2.2 · kąt naciśnięcia przycisku

Projekt PlatformIO dla ESP32-C3 SuperMini, na podstawie Wudker/SmartRoom 5bfc457. Dotyczy wyłącznie lampki biurkowej. Sterownik pasków LED jest osobnym urządzeniem.

## Wi-Fi i panel E.W.A. 2.2

Po `WiFi.begin(ssid, password)` sterownik ustawia limit mocy nadajnika na 8,5 dBm przez `WiFi.setTxPower(WIFI_POWER_8_5dBm)`. W razie niepowodzenia wypisuje ostrzeżenie przez port szeregowy przy 115200 baud i kontynuuje uruchamianie. Nie musisz dopisywać tej komendy samodzielnie.

Jeśli w panelu [E.W.A.](http://192.168.0.34:1880/ewa) widzisz sekcję **Zaawansowane → Serwo lampki**, wystarczy zaktualizować ESP32-C3. Gdy sekcji brakuje, panel na Pi 3 wymaga aktualizacji do wersji E.W.A. 2.2. Ten ZIP zawiera wyłącznie projekt lampki do repozytorium SmartRoom.

## Wgranie

1. Rozpakuj ZIP do katalogu głównego SmartRoom, łącząc katalogi Software. Zachowaj dotychczasowy plik `Software/SmartRoom_Desk_lamp/SmartLamp/src/Secret_keys.cpp`.
2. Gdy nie masz tego pliku, skopiuj `Secret_keys.cpp.example` do `src/Secret_keys.cpp` i wpisz własne Wi-Fi oraz IP brokera Pi 3. Do Gita wgrywaj jedynie wzór. Sprawdź, czy w src jest dokładnie jedna definicja danych połączenia.
3. W PlatformIO otwórz katalog `Software/SmartRoom_Desk_lamp/SmartLamp`. Użyj środowiska `esp32-c3-super-mini`. Wybierz Build i Upload. Z terminala w tym katalogu możesz użyć `pio run -e esp32-c3-super-mini -t upload`. Monitor szeregowy pracuje z prędkością 115200.
4. Podczas startu serwo ustawia się na 40°. Przed uruchomieniem sprawdź swobodę ruchu ramienia. Po połączeniu odśwież /ewa i otwórz **Zaawansowane → Serwo lampki**.

## Ustawienie mechanizmu

Domyślny kąt nacisku to 90°, powrót pozostaje na 40°. Zapisujesz bezwzględną pozycję serwa. Ustawienie 85° oznacza ruch z 40° do 85°, czyli wychylenie o 45°. Serwo jest na GPIO 1. Po 500 ms sterownik zleca powrót i czeka kolejne 500 ms.

- W panelu wybierz kąt i kliknij **Ustaw**. Sam zapis nie wykonuje ruchu. Sprawdź wartość zgłoszoną przez ESP32. Zmiany trafiają do pamięci NVS i pozostają po restarcie.
- Do pojedynczej próby służy **Przełącz lampkę**. Sterownik nie mierzy faktycznego kąta ani stanu żarówki. Stan ramienia informuje o przebiegu polecenia.
- Dopuszczone programowo wartości to całkowite 41–120°. Ten zakres nie został zmierzony na Twojej lampce. Zacznij od dotychczasowego ustawienia, jeśli działało prawidłowo. Zmieniaj kąt małymi krokami. Przerwij próbę przy oporze, buczeniu lub dociskaniu do ogranicznika.
- Aby przywrócić poprzednie zachowanie, wpisz 90° i zatwierdź. Po zmianie kąta nie musisz ponownie wgrywać programu.

## MQTT

| Temat | Wartość |
| --- | --- |
| `smartroom/workshop/lamp/availability` | online lub offline |
| `smartroom/workshop/lamp/press_angle/set` | Liczba 41–120 w zapisie dziesiętnym, bez znaku stopni i zer z przodu |
| `smartroom/workshop/lamp/press_angle/state` | Kąt używany przez sterownik |
| `smartroom/workshop/lamp/set` | Wyślij 1, aby nacisnąć przycisk raz. Sterownik sam wyzeruje polecenie |
| `smartroom/workshop/lamp/state` | 1 podczas ruchu, 0 po powrocie |

Publikuj komendy bez retain. Przykład ustawienia 85° z Pi 3 nie porusza ramieniem.

```bash
mosquitto_pub -h 127.0.0.1 -t smartroom/workshop/lamp/press_angle/set -m 85
mosquitto_sub -h 127.0.0.1 -t smartroom/workshop/lamp/press_angle/state -C 1 -W 5
```

Test parsera na komputerze z g++ uruchomisz z katalogu projektu.

```bash
g++ -std=c++11 -Isrc tests/angle_test.cpp -o /tmp/angle_test && /tmp/angle_test
```
