# Проверки предыдущего этапа runtime — 18.12.2026

Исходные исправления сохранены локальным коммитом `87b7e1d` с авторством из конфигурации Git. Отправки в remote не выполнялось. Следующий этап находится в рабочем дереве.

## Кросс-сборки

Arduino CLI 1.6.1, Arduino-ESP32 3.3.7. Все 12 примеров собраны для каждой из трёх плат: 36 успешных сборок. Это компиляция/линковка прошивки, без загрузки на физическую плату.

| Пример | ESP32 | ESP32-C3 | ESP32-S3 |
| --- | --- | --- | --- |
| benchmark | passed | passed | passed |
| board_soak | passed | passed | passed |
| bool | passed | passed | passed |
| comparison | passed | passed | passed |
| float_string | passed | passed | passed |
| freertos_events | passed | passed | passed |
| input_max_min | passed | passed | passed |
| loops | passed | passed | passed |
| math | passed | passed | passed |
| math2 | passed | passed | passed |
| nonblocking | passed | passed | passed |
| standard_libraries | passed | passed | passed |

## Host-тесты

Команда: `ASAN_OPTIONS=detect_leaks=1 tests/host/run.sh`. Успешно завершены AddressSanitizer, UndefinedBehaviorSanitizer и LeakSanitizer.

- 79 регрессионных сценариев и проверок компиляции исходников примеров.
- Интеграционные сценарии: short-circuit, break/continue, namespaces, native/file aliases, рамки вызовов, пустые строки, GC, квоты, async input, виртуальные часы, переполнение времени, one-shot/periodic таймеры, отмена и бюджеты tick.
- Передача событий из другого потока, порядок FIFO, переполнение очереди, fake peripheral transport.
- Нагрузочный прогон: 10000 событий с проверкой порядка, отсутствия потерь, сохранения работоспособности и стабилизации учтённой памяти.

## Монитор стенда

`python3 -m unittest discover -s tests/hardware -p 'test_*.py'`: 6 тестов прошли. Проверены успешная телеметрия, её отсутствие, зависание/сброс счётчика, потери/ошибки, watchdog/panic. Тесты монитора используют подставной serial, не физическую ESP32.

## Статические проверки

- `cpplint` с фильтрами и длиной строки 130 из существующего CI: без ошибок.
- YAML всех workflow прочитан парсером PyYAML без ошибок.
- `git diff --check`: без замечаний.

## Что здесь не подтверждено

- Физический 24-часовой прогон: платы/serial-устройства нет.
- UART loopback, реальные устройства I²C/SPI, GPIO IRQ, электрические ADC/PWM, реальные задержки и heap/stack на платах.
- Arduino-ESP32 3.0.7 добавлен в CI-матрицу, но локально кросс-сборки выполнялись на 3.3.7.
- Консервативный бюджет VM не является перехватом всех malloc компилятора, Arduino/FreeRTOS и произвольных C++ callbacks; tick не прерывает native callback.

Стендовые команды и API: [руководство](runtime-esp32.ru.md). Дальнейшие возможности: [план](esp32-roadmap.ru.md).
