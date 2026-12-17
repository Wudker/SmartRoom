# SmartRoom • sterownik LED 2.0

Projekt PlatformIO na ESP32-C3. Bazą jest Wudker/SmartRoom, commit 5bfc457, folder Software/SmartRoom_Led_Strip. Paczka dotyczy tylko sterownika. Do uruchomienia scen wystarczy istniejący broker MQTT.

## Wgranie w VS Code

1. Zachowaj swój lokalny plik `Software/SmartRoom_Led_Strip/src/Secret_keys.cpp`. Nie udostępniaj go na GitHubie.
2. Skopiuj folder `Software` z ZIP-a do katalogu głównego SmartRoom, scal katalogi i zastąp pliki projektu LED. Nie usuwaj pozostałych projektów. Możesz też otworzyć rozpakowany projekt osobno i skopiować do niego swój plik z danymi Wi-Fi.
3. Jeśli nie masz tego pliku, skopiuj `Secret_keys.cpp.example` do `src/Secret_keys.cpp`, uzupełnij SSID, hasło i adres brokera. Wzór podaje 192.168.0.34. W `src` ma być tylko jeden plik definiujący te trzy zmienne. Usuń z kompilacji stare kopie, np. `Secret_keys.example.cpp`. Projekt zachowuje połączenie z brokerem bez hasła na porcie 1883.
4. W PlatformIO wybierz **Open Project** i wskaż **Software/SmartRoom_Led_Strip** z plikiem platformio.ini. Wykonaj **Clean → Build → Upload** przez USB. Alternatywnie w terminalu PlatformIO w tym samym folderze wykonaj poniższe polecenia.

```powershell
pio run -t clean
pio run
pio run -t upload
```

Po resecie oba paski startują zgaszone. Przycisk na GPIO 8 przełącza półkę. Na brokerze sprawdź `smartroom/workshop/led_controller/availability` i wartość `online`. Dane sprzętu odpowiadają dotychczasowemu projektowi.

| Wyjście | GPIO | Liczba LED | Kolejność domyślna |
|---|---:|---:|---|
| Półka | 5 | 12 | RGB |
| Łóżko | 6 | 20 | RBG |
| Diagnostyka przycisku | 2 | 1 | GRB |

Piny znajdziesz w src/Pins.h, długości w src/Scenes.h. Stan scen, jasność i czas nie są zapisywane przy zaniku zasilania. Utrata połączenia z brokerem nie zeruje odliczania rozpoczętej sceny.

## Pierwsze 75 sekund po wgraniu

W MQTT Explorer publikuj zawartość plików z examples jako zwykły JSON. Dla każdej sceny użyj tego samego tematu, QoS 0 i wyłącz **Retain**. Nie wysyłaj samej nazwy pliku.

```text
smartroom/workshop/led_controller/scene/set
```

1. **test_RGB.json** — oba paski przy 20% jasności. Oczekuj kolejno czerwonego, zielonego, niebieskiego i białego. Po 15 sekundach wróci wcześniejszy stan.
2. **wschod_test.json** — oba paski rozjaśnią się przez 30 sekund do 40% i pozostaną zapalone.
3. **dobranoc_test.json** — oba paski ocieplą barwę i zgasną po 30 sekundach. Jeśli wywołasz tę scenę na zgaszonych paskach, pozostaną zgaszone.
4. **ognisko.json** i **kominek.json** — wyślij kolejno, aby uruchomić dwie niezależne animacje. **zgas.json** wyłącza natychmiast oba paski.

Jeśli masz mosquitto_pub, alternatywnie wykonuj po jednym poleceniu z katalogu projektu. Poczekaj na zakończenie każdego testu. Zmień adres, jeżeli broker działa pod innym IP.

```powershell
mosquitto_pub -h 192.168.0.34 -t smartroom/workshop/led_controller/scene/set -f examples/test_RGB.json
mosquitto_pub -h 192.168.0.34 -t smartroom/workshop/led_controller/scene/set -f examples/wschod_test.json
mosquitto_pub -h 192.168.0.34 -t smartroom/workshop/led_controller/scene/set -f examples/dobranoc_test.json
```

## Korekcja kolorów bez kolejnego wgrywania

W każdej komendzie kolor ma postać RRGGBB lub #RRGGBB. Czerwony to zawsze FF0000. Nie zamieniaj ręcznie kanałów po stronie nadawcy. Domyślne RBG dla łóżka wynika z wcześniejszej obserwacji, że przy GRB czerwony dawał niebieski, zielony czerwony, a niebieski zielony.

Aby zmienić kolejność, wyślij sam tekst, np. `RBG`, na odpowiedni temat. Do wyboru RGB, RBG, GRB, GBR, BRG, BGR. Ustawienie jest zapisywane w NVS po zmianie, osobno dla obu wyjść. Sprawdź wynik na /state i ponów test. Poniższe dwa polecenia przywracają domyślne ustawienia.

```powershell
mosquitto_pub -h 192.168.0.34 -t smartroom/workshop/led_bed/order/set -m RBG
mosquitto_pub -h 192.168.0.34 -t smartroom/workshop/led_shelf/order/set -m RGB
```

Jeżeli kolejność jest nieznana, ustaw tymczasowo RGB na jednym pasku i wykonaj test. Zapisz pierwsze litery **rzeczywiście widocznych** barw w angielskich nazwach. Na przykład czerwony, niebieski, zielony dają RBG. Wyślij wynik do tego paska i powtórz test. Kolejność kanałów nie kalibruje odcieni ani temperatury bieli.

## Sceny i czas

**Dobranoc** działa od bieżącej klatki każdego świecącego paska. Sterownik zatrzymuje ruch, ociepla barwę i zmniejsza jasność po krzywej kwadratowej do zera. Nie włącza wyłączonego wyjścia. Po upływie czasu stan zasilania obu wybranych stref to 0. Nie steruje lampką z serwem. Można w każdej chwili wydać nowe polecenie osobno dla jednej strefy.

```json
{"target":"both","effect":"sleep","duration_s":1800}
```

**Wschód** zaczyna się od ciemności. Po rozjaśnieniu zostaje końcowa barwa. Sterownik liczy czas od odebrania wiadomości. Wyślij ją o porze rozpoczęcia wschodu. Sam sterownik nie planuje budzika.

```json
{"target":"bed","effect":"sunrise","duration_s":1800,"brightness":75,"direction":"center_out"}
```

| Pole | Wartości |
|---|---|
| target | bed, shelf, both lub all |
| effect | Nazwa z listy poniżej. Scena uruchamia wybrane wyjście, poza wygaszaniem i off. |
| brightness | 0–100%. Domyślnie aktualny poziom, wschód 100%, night_light i moonlight ok. 5%. Wygaszanie startuje z bieżącej klatki. |
| duration_s | 1–86400 sekund. Brak czasu oznacza pracę ciągłą lub czas domyślny efektu. |
| transition_s | 0–600 s na przejście od ostatniej klatki, w ramach czasu sceny. Wygaszanie ma własny przebieg. |
| speed, intensity | 0–100. Tempo ruchu oraz siła migotania ognia, gwiazd i iskier. Nie zmieniają czasu wschodu ani wygaszania. |
| color, color_secondary | Kolor bazowy np. solid, breath, scanner, meteor. Drugi kolor dla gradient i wave. Ognisko i słońce mają własne barwy. |
| sync_mode | Dla obu pasków sync (domyślny), mirror (odbicie), combined (półka, potem łóżko jako 32 LED), independent (osobne źródła migotania). Dla różnych efektów wyślij dwie komendy z osobnymi target. |
| direction | forward, reverse, center_out. Wschód i zachód w trybie forward są równomierne. |
| on_finish | off, hold (zatrzymanie klatki), restore (wznowienie poprzedniej sceny), loop, fade_out (ostatnie maks. 5 sekund). Wygaszanie zawsze kończy się off. |
| id | Opcjonalne 1–32 liter ASCII, cyfr lub łączników. Odpowiedź na smartroom/workshop/led_controller/scene/ack zawiera id i ok. Potwierdza przyjęcie, nie koniec animacji. |

**Własne sekwencje** obsługują 2–16 punktów w keyframes. Każdy punkt zawiera sekundę, kolor i procent jasności względem limitu sceny. Pierwszy czas musi wynosić 0, kolejne muszą rosnąć. Ostatni wyznacza długość sekwencji. Zobacz examples/wlasna_sekwencja.json. Cała wiadomość może mieć do 2048 bajtów.

### Lista trybów obu wyjść

- Światło użytkowe — solid, sunrise, sunset, sleep, soft_on, soft_off, night_light, reading, focus, moonlight.
- Nastrój — fire, fireplace, embers, candle, aurora, ocean, forest, clouds, stars, lava, breath.
- Ruch — comet, rainbow, reactor_gate, arc_reactor, repulsor_charge, suit_boot, scanner, wave, meteor, gradient, sparkle, color_cycle.
- Sygnalizacja — progress, countdown, notification, listening, thinking, speaking, success, error, alarm, pomodoro. To animacje uruchamiane ręcznie. Progress bez czasu pokazuje procent z pola intensity.
- Pozostałe — sequence, playlist, off.

Domyślne czasy to 30 min dla sunrise, sunset i sleep, 3 s dla soft_on i soft_off, 4 s z przywróceniem stanu dla notification, success i error, 60 s dla countdown oraz 25 min dla pomodoro. Dla zwykłego efektu z czasem domyślne zakończenie to off. Restore ma jeden poziom pamięci. Na czas powiadomienia poprzednie odliczanie jest wstrzymane.

## Dotychczasowe sterowanie MQTT

Prefiks strefy to `smartroom/workshop/led_bed` lub `smartroom/workshop/led_shelf`. Polecenia również tutaj wysyłaj bez Retain. Sterownik publikuje zapamiętane stany.

| Końcówka | Znaczenie |
|---|---|
| /set, /state | 1 lub 0. Wyłączenie zatrzymuje scenę. |
| /brightness/set, /brightness/state | Limit jasności 0–255. Nie pokazuje jasności każdej klatki. |
| /color/set, /color/state | Kolor bazowy obu stref. Ustawienie wybiera tryb stały i nie zapala zgaszonego paska. |
| /order/set, /order/state | Kolejność kanałów |
| /effect/current/state | Aktywny efekt lub off |
| /remaining_s/state | Sekundy do końca albo 0 dla braku odliczania |
| /breath_period_s/set, /breath_period_s/state | Łóżko, 0 to światło stałe, 1–10 to okres oddychania w sekundach. |
| /effect/NAZWA/set, /effect/NAZWA/state | Półka, wybór efektów do playlisty przez 0 lub 1. Przynajmniej jeden pozostaje aktywny. |

Playlista zawiera comet, rainbow, reactor_gate, arc_reactor, repulsor_charge, suit_boot i breath. Zmienia wzór co 6 sekund. Ustawienie składnika wybiera playlistę na półce. Samodzielną animację wybieraj przez scene/set. W trybie sync oba paski mają wspólny czas, ale zachowują własne limity jasności, chyba że podasz wspólną jasność.

## Testy

Projekt zbudowano w PlatformIO z przykładowym plikiem konfiguracyjnym. Testy C++ obejmują parser JSON, wszystkie tryby, 72 000 klatek wygaszania, przepełnienie millis(), przerwanie sceny, synchronizację, powrót z powiadomienia i 15 przykładów. Testy programowe nie obejmują fizycznych diod, przycisku ani połączenia z domowym brokerem.

Po zainstalowaniu zależności PlatformIO testy można powtórzyć na komputerze z g++ z katalogu projektu.

```bash
g++ -std=c++11 -Isrc -I.pio/libdeps/adafruit_qtpy_esp32c3/ArduinoJson/src src/Scenes.cpp src/Commands.cpp tests/scenes_test.cpp -o scenes_test
./scenes_test examples/*.json
```
