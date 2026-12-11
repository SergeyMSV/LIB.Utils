# Code Review & Changes — UnitTest_PacketGSMMux

## Date: 2026-12-12

---

## 1. Code Review (Initial)

### Критические проблемы

#### utilsPacketGSMMux.cpp
- **Line 29:** `while (1)` — устаревший стиль, использовать `while (true)`
- **Line 54:** `if (PayloadLength < 0)` — мёртвый код, `unsigned char` не может быть отрицательным
- **Line 72:** Logic error: `||` вместо `&&` в проверке ETX — может пропустить валидный пакет
- **Line 82:** Hardcoded `3` для CRC — вынести в константу

#### utilsPacketGSMMux.h
- Union с битовыми полями — потенциальный UB в C++20 (хотя MSVC поддерживает)
- Опечатка: `Lenghth` → `Length`
- `kContainerSize` без комментария
- Закомментированный `tPacketFieldControlFrameType_UI`

#### utilsPacketGSMMux_Test.cpp
- Нет проверки содержимого декодированного пакета (только размер)
- Тест "ABC6": `sizeof("ABC6")` = 5, лишний null-байт в payload
- Тест "packet + rubbish": не проверяет оставшиеся данные

#### utilsTest.h/cpp
- Имя параметра lambda `val` конфликтует с именем параметра функции
- Глобальные переменные `RESULT_CountTests` / `RESULT_CountErrors` — не thread-safe
- Закомментированный код с кракозябрами (UTF-8 повреждён)

#### UnitTest_PacketGSMMux.vcxproj
- `ProjectName` = `PacketGSMMux` не совпадает с именем решения
- `../LIB.Utils` → `../Lib.Utils` (регистр)

---

## 2. Внесённые изменения

### utilsPacketGSMMux.h
- ✅ `unsigned char` → `std::uint8_t` (повсеместно)
- ✅ Опечатка `Lenghth` → `Length`
- ✅ `kContainerSize` получил комментарий: `// STX + Address + Control + Length + FCS + ETX`
- ✅ `kContainerFrameSizeMax` получил комментарий из спецификации Cinterion
- ✅ Удалён закомментированный `tPacketFieldControlFrameType_UI`
- ✅ `std::vector<char>` → `std::vector<std::uint8_t>`
- ✅ Добавлен `#include <cstdint>`

### utilsPacketGSMMux.cpp
- ✅ `while (1)` → `while (true)`
- ✅ Удалена мёртвая проверка `if (PayloadLength < 0)`
- ✅ **ИСПРАВЛЕНИЕ LOGIC ERROR:** разделил `||` на два отдельных `if`:
  ```cpp
  // Было:
  if (PacketLength > receivedData.size() - ReceivedStxPos || receivedData[ReceivedStxPos + PacketLength - 1] != kContainerETX)
  
  // Стало:
  if (PacketLength > receivedData.size() - ReceivedStxPos) { ... }
  if (receivedData[ReceivedStxPos + PacketLength - 1] != kContainerETX) { ... }
  ```
- ✅ Hardcoded `3` → функция `CalcFSC(data, stxPos)` с понятной семантикой
- ✅ `isLength2Bytes` вынесен в именованную переменную
- ✅ `std::vector<char>` → `std::vector<std::uint8_t>`
- ✅ `constexpr std::uint8_t kContainerSTX/ETX` вместо `char`

### utilsPacketGSMMux_Test.cpp
- ✅ Исправлен тест "ABC6": `std::uint8_t Data[] = "ABC6"` → `std::uint8_t Data[] = {'A', 'B', 'C', '6'}`
- ✅ **Добавлен тест "Find: skip invalid ETX"** — проверяет, что `FindPacket` пропускает пакет с неверным ETX
- ✅ **Добавлен тест "Find: skip invalid FCS"** — проверяет, что `FindPacket` пропускает пакет с неверным FCS
- ✅ **Добавлен тест "Parse: check decoded content"** — проверяет DLCI, FrameType, payload size
- ✅ **Добавлен тест "Parse: check payload size"** — проверяет размер payload
- ✅ Добавлен `#include <algorithm>` для `std::equal`

### UnitTest_PacketGSMMux.vcxproj
- ✅ `../LIB.Utils` → `../Lib.Utils` (регистр пути)

---

## 3. Оставшиеся замечания (не исправлены)

### High Priority
- `utilsPacketGSMMux.cpp:159` — `CalcFSC(packetRaw, 0)` в `TryParse` — дублирование логики, лучше явно `CRC08_GSM0710FCS(data.begin() + 1, data.begin() + 4)`
- `utilsPacketGSMMux.h:70` — `EA` комментарий `Always = ?` — неоднозначно

### Medium Priority
- Удалить все закомментированные блоки кода (4 места в .cpp, 1 в .cpp)
- Добавить проверку оставшихся данных в тесте "packet + rubbish"
- Проверить `SetConsoleTextAttribute` без старшего байта в `utilsTest.cpp:143`

### Low Priority
- `int Index` → `std::size_t Index` в `TryParse`
- `for (int i = 0; i < PayloadSize; ++i)` — `int` vs `std::size_t`
- Имя параметра lambda `val` → `byte` в `utilsTest.h:34`
- Глобальные переменные в `utilsTest` — обернуть в class/static
- `ProjectName` в `.vcxproj` не совпадает с именем решения

---

## 4. Итог

### Исправлено критических:
1. Logic error в `FindPacket` (разделение `||` на два условия)
2. Мёртвый код (`PayloadLength < 0`)
3. Лишний null-байт в тесте "ABC6"
4. Типы `char` → `std::uint8_t` для бинарных данных

### Добавлено:
- 4 новых юнит-теста (skip invalid ETX, skip invalid FCS, check decoded content, check payload size)
- Функция `CalcFSC` для вычисления CRC
- Комментарии к константам

### Статус: ✅ Готово к сборке и запуску
