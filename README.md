# ЛР4: Регистратор температуры

## Описание

Программа получает данные о температуре через последовательный порт,
сохраняет сырые измерения и вычисляет агрегированную статистику:
- Среднее за каждый час → `hourly.csv`
- Среднее за каждые сутки → `daily.csv`

Поддерживается восстановление после перезапуска и очистка устаревших данных.

## Структура проекта

| Файл | Назначение |
|------|-----------|
| `serial.cpp/hpp` | Интерфейс последовательного порта (Linux/Windows) |
| `decoder.cpp/hpp` | Декодирование потока байтов в числа |
| `storage.cpp/hpp` | Запись CSV, агрегация, очистка, восстановление |
| `main.cpp` | Регистратор (logger) |
| `simulator.cpp` | Имитатор датчика температуры |
| `decoder_test.cpp` | Тесты декодера (4 теста) |
| `storage_test.cpp` | Тесты хранилища (5 тестов) |

## Сборка

### Linux
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build

### Windows (MinGW + Git Bash)
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build

## Запуск

### Linux (через socat)
socat -d -d pty,raw,echo=0 pty,raw,echo=0 &
./build/logger /dev/pts/2
./build/simulator /dev/pts/3

### Windows (через com0com)
./build/logger.exe COM20
./build/simulator.exe COM21

## Тесты

./build/decoder_test     # 4 PASS
./build/storage_test     # 5 PASS

## Формат файлов

### raw.csv (хранится 24 часа)
timestamp,temp
1765440000,20.00

### hourly.csv (хранится календарный месяц)
start,count,mean
1765440000,60,21.50

### daily.csv (хранится с начала года)
start,count,mean
1765382400,1440,21.30

## Кроссплатформенность

Условная компиляция #ifdef _WIN32:

| Операция | Linux | Windows |
|----------|-------|---------|
| Открытие порта | open() | CreateFile() |
| Чтение | read() | ReadFile() |
| Запись | write() | WriteFile() |
| Закрытие | close() | CloseHandle() |
| UTC время | gmtime_r() + timegm() | gmtime_s() + _mkgmtime() |

## Автор

Студент SLAVakone
