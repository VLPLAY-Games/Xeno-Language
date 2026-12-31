Данные, файлы/NVS, режимы сна и CLI/Serial REPL: [руководство 1.0.2](docs/data-storage-cli.md).

Числа производительности ниже относятся к прежней версии VM. Для 1.0.2 нужны повторные замеры на плате: учёт памяти, GC и кооперативный планировщик добавляют работу.

Исполнение порциями, память, события, периферия и стенд: [руководство](docs/runtime-esp32.md).

Функции, импорт и подключаемые библиотеки: [руководство](docs/functions-and-libraries.md). План развития под ESP32: [список](docs/esp32-roadmap.md).

[![Active](https://img.shields.io/badge/Project-Active-brightgreen.svg)](#)
[![Last Commit](https://img.shields.io/github/last-commit/VLPLAY-Games/Xeno-Language)](#)

[![Version](https://img.shields.io/badge/Version-1.0.2-lightgrey.svg)](#)
[![Platform](https://img.shields.io/badge/Platform-ESP32-orange.svg)](#)
[![Language](https://img.shields.io/badge/Language-C%2B%2B-brightgreen.svg)](#)
[![License](https://img.shields.io/badge/License-Apache_2.0-blue.svg)](https://opensource.org/licenses/Apache-2.0)

[![Arduino Library](https://www.ardu-badge.com/badge/Xeno-Language.svg?)](https://www.ardu-badge.com/Xeno%20Language)

[![Arduino Lint](https://github.com/VLPLAY-Games/Xeno-Language/actions/workflows/arduino-lint.yml/badge.svg)](https://github.com/VLPLAY-Games/Xeno-Language/actions/workflows/arduino-lint.yml)
[![cpplint](https://github.com/VLPLAY-Games/Xeno-Language/actions/workflows/cpplint.yml/badge.svg)](https://github.com/VLPLAY-Games/Xeno-Language/actions/workflows/cpplint.yml)

- [Read in English](README.md) 
- [Read in Japanese](README.ja.md)

# Xeno Language

**Xeno Language** — компактный, безопасный интерпретируемый язык и виртуальная машина для экосистемы **ESP32 (Arduino)**.  
Реализовано как: **компилятор → байткод → VM** с встроенными командами для чисел, строк, ветвлений, циклов и базового управления GPIO.

**Разработчик: VL_PLAY Games**

---

## 🚀 Краткое описание

✨ **Основные моменты**
- Выполнение кода из файлов `.xeno` или из встроенных строк с исходным кодом.  
- Лёгкий и легко встраиваемый практически в любой проект на ESP32.  
- Разработан для хобби, образования и простых задач автоматизации.

⚡️ **Производительность**
- По бенчмаркам Xeno примерно **~26× медленнее, чем эквивалентный нативный C++**, в зависимости от нагрузки (см. `benchmark.ino`).  
- По сравнению с другими интерпретируемыми языками для MCU (MicroPython, Lua), производительность Xeno находится в том же диапазоне — точные различия зависят от типа кода и сценария использования. Используйте `benchmark.ino` для сравнений по конкретной нагрузке.
### ⚔️ Сравнение производительности языков

| Функция / Язык              | **Xeno** 🧠       | **MicroPython** 🐍       | **Lua (NodeMCU)** 🌙    | **C++ (Нативный)** ⚙️     |
|-----------------------------|:-----------------:|:------------------------:|:----------------------:|:-------------------------:|
| Скорость выполнения (vs C++)| ~26× медленнее    | ~18× медленнее *(прибл.)*| ~20× медленнее *(прибл.)*| 🥇 Базовый уровень         |
| Использование памяти (RAM)  | [+43,48 KiB RAM](docs/memory-footprint-esp32c3.md)   | Среднее (~30 KB)         | Среднее (~25 KB)        | Высокий контроль (ручной) |
| Работа с файлами            | ✅ `.xeno` файлы   | ✅ `.py` файлы           | ✅ `.lua` файлы         | ⚠️ Только компиляция       |
| Доступ к железу (GPIO и т.д)| GPIO, UART, I²C, SPI, ADC, PWM | ✅ Богатый | ✅ Богатый | ✅ Полный |
| Удобство встраивания        | ⭐️⭐️⭐️⭐️⭐️        | ⭐️⭐️⭐️⭐️               | ⭐️⭐️⭐️⭐️               | ⭐️⭐️                     |
| Простота языка              | Умеренно простой  | Простой                 | Умеренно               | Сложный                   |
| Встраивание в C++ проекты   | ✅ Полностью встраиваемый | ⚠️ Ограничено (отдельный рантайм) | ⚠️ Ограничено (отдельный рантайм) | — |
| Идеальные случаи использования | Обучение, быстрая логика, скрипты внутри приложения | Прототипирование, IoT | Сценарии автоматизации | Критичные по производительности задачи |

> ⚡ **Примечания:**  
> - Соотношения скорости для **Xeno** измерялись на **ESP32-C3 @160 MHz**. Значения для MicroPython и Lua приведены приблизительно и будут меняться в зависимости от нагрузки. См. `benchmark.ino` для деталей.  
> - **Преимущество Xeno:** в отличие от MicroPython или Lua в большинстве ESP32 рабочих процессов, **Xeno можно встроить прямо в существующую C++-прошивку** — отдельная прошивка интерпретатора не требуется.  
> - **GPIO и периферия:** версия 1.0.2 включает GPIO, UART, I²C, SPI, ADC и PWM. Разрешения пинов и ограничения описаны в руководстве исполнения.

---

## Системные требования

### Аппаратное обеспечение
- Любой микроконтроллер класса ESP32 (ESP32, ESP32‑S2 и т.д.)  
- Измеренный дополнительный flash библиотеки 1.0.0: **277,64 KiB** плюс код приложения; [измерения ESP32-C3](docs/memory-footprint-esp32c3.md).
- Измеренный дополнительный RAM с пустой программой: **43,48 KiB**; дополнительно нужен запас для компилятора, скрипта, пиков heap и периферии.

### Программное обеспечение
- ESP32 Arduino core: **3.2.0+**  
- Arduino IDE: **2.0+**

> Примечание: фактическое использование памяти зависит от включённых функций, строк и примеров. Если у вас мало памяти, удалите неиспользуемые функции и уменьшите значения `MAX_*` в конфигурационных заголовках.

---

## Быстрый старт

### Установка
**Способ 1: Менеджер библиотек (Рекомендуется)**
- В Arduino IDE: Сервис → Управление библиотеками...
- Найдите "Xeno Language"
- Нажмите "Установить"

**Способ 2: Ручная установка**
- Скачайте последнюю версию библиотеки из [раздела Releases](https://github.com/VLPLAY-Games/Xeno-Language/releases)
- В Arduino IDE: Скетч → Подключить библиотеку → Добавить .ZIP библиотеку...
- Выберите скачанный файл `Xeno-Language-vX.X.X.zip`

Примеры использования находятся в меню: Файл → Примеры → Xeno Language

### Минимальный пример для Arduino / ESP32
```cpp
#include <XenoLanguage.h>

XenoLanguage xeno;

void setup() {
  Serial.begin(115200);

  String program = R"(
    print "Hello from Xeno!"
    halt
  )";

  xeno.compile(program);
  xeno.run();
}

void loop() {
  // Optionally use xeno.step() for single-step execution or poll status
}
```

---

## Обзор языка

### Базовые команды
- `print "text"` — выводит текстовую строку.  
- `print $var` — выводит значение переменной.  
- `set var expr` — присваивает переменную (поддерживает выражения).  
- `input var` — запрашивает ввод через Serial (сохраняется как строка, число или булево значение).  
- `halt` — останавливает выполнение программы.  
- `led <pin> on|off` — переключает разрешённый GPIO-пин.  
- `delay <ms>` — задержка в миллисекундах (с ограничением).  
- Арифметические операторы: `+`, `-`, `*`, `/`, `%`, `^` (степень).  
- Функции (нужен `import math`): `abs()`, `sqrt()`, `sin()`, `cos()`, `tan()`, `max()`, `min()`.
- Константы (нужен `import math`): `M_PI`, `M_E`, `M_TAU`, `M_SQRT2`, `M_SQRT3`, `P_LIGHT_SPEED`.
- Управление потоком: `if ... then ... else ... endif`, `for var = start to end ... endfor`.  
- Булевы значения: `true`, `false`.  
- Однострочные комментарии: `//`.

### Быстрые примеры синтаксиса
```
// Комментарии
print "Hello World"
led 13 on
delay 1000

// Переменные
set x 10
set name "Xeno"
set flag true
print $x
print $flag

// Арифметика
set result (x + 5) * 2

// Условия
if x > 5 then
print "More than 5"
endif

// Циклы
for i = 1 to 10
print $i
endfor

// Булевы операции
set a true
set b false
if a == true then
print "a is true"
endif
```

### Операции и сравнения
- Арифметика: `+ - * / % ^`, `abs()`, `sqrt()`, `sin()`, `cos()`, `tan()`, `max()`, `min()`  
- Константы (нужен `import math`): `M_PI`, `M_E`, `M_TAU`, `M_SQRT2`, `M_SQRT3`, `P_LIGHT_SPEED`
- Сравнения: `== != < > <= >=` 
- Управление: `if/then/else/endif`, `for/endfor`  
- Периферийные команды: `print`, `led on/off`, `delay`  
- Типы данных: целые числа, числа с плавающей точкой, строки, булевы значения

---

## Виртуальная машина (VM)

* Выполняет скомпилированный байткод с runtime-стеком, таблицей переменных и таблицей строк.
* Встроенные проверки: переполнение стека, неверная операция, деление на ноль, проверка границ.
* API (`class XenoLanguage`):

  * `bool compile(const String& source)` — компилирует исходник в байткод.
  * `bool run()` — выполняет байткод.
  * `void step()` — выполняет одну инструкцию.
  * `void stop()` — останавливает выполнение.
  * `bool isRunning() const` — проверяет состояние выполнения.
  * `void printCompiledCode()` — печать байткода и таблицы строк.
  * `void setMaxInstructions(uint32_t max_instr)` — устанавливает предел инструкций.

  * `setStringLimit(256)`           // Макс. длина строки  
  * `setVariableNameLimit(32)`      // Макс. длина имени переменной  
  * `setExpressionDepth(32)`        // Макс. глубина выражений  
  * `setLoopDepth(16)`              // Макс. глубина циклов  
  * `setIfDepth(16)`                // Макс. глубина if/else  
  * `setStackSize(256)`             // Размер стека  

  * `setAllowedPins({2,3,13})`      // Настройка разрешённых пинов  
  * `addAllowedPin(5)`              // Добавить пин  
  * `removeAllowedPin(13)`          // Удалить пин  

  * `compile_and_run("print 'Hello World'")` — обёртка для компиляции и немедленного запуска.

  * Получение версий:  
    `getLanguageVersion()`.

---

## Безопасность и ограничения

### Значения по умолчанию

* `max_string_length = 256`
* `max_variable_name_length = 32`
* `max_expression_depth = 32`
* `max_loop_depth = 16`
* `max_if_depth = 16`
* `max_stack_size = 256`
* `current_max_instructions = 10000`
* `allowed_pins = {}` — разрешённые пины задаются явно.

### Минимальные / максимальные пределы

* `MIN_STRING_LENGTH = 1`, `MAX_STRING_LENGTH_LIMIT = 4096`
* `MIN_VARIABLE_NAME_LENGTH = 1`, `MAX_VARIABLE_NAME_LENGTH_LIMIT = 256`
* `MIN_EXPRESSION_DEPTH = 1`, `MAX_EXPRESSION_DEPTH_LIMIT = 256`
* `MIN_LOOP_DEPTH = 1`, `MAX_LOOP_DEPTH_LIMIT = 64`
* `MIN_IF_DEPTH = 1`, `MAX_IF_DEPTH_LIMIT = 64`
* `MIN_STACK_SIZE = 16`, `MAX_STACK_SIZE_LIMIT = 2048`
* `MIN_INSTRUCTIONS_LIMIT = 1000`, `MAX_INSTRUCTIONS_LIMIT = 1000000`
* `MIN_PIN_NUMBER = 0`, `MAX_PIN_NUMBER = 255`

> Все setter-ы проверяют диапазоны и отклоняют неверные значения.

--- 

## Байткод / Операнды (кратко)

Типичные опкоды VM включают:
```
OP_NOP, OP_PRINT, OP_PRINT_NUM, OP_PUSH, OP_POP,
OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD,
OP_POW, OP_ABS, OP_SQRT, OP_MAX, OP_MIN,
OP_SIN, OP_COS, OP_TAN,
OP_STORE, OP_LOAD,
OP_JUMP, OP_JUMP_IF,
OP_INPUT, OP_DELAY, OP_LED_ON, OP_LED_OFF,
OP_PUSH_FLOAT, OP_PUSH_STRING, OP_PUSH_BOOL,
OP_EQ, OP_NEQ, OP_LT, OP_GT, OP_LTE, OP_GTE,
OP_HALT
```

---

## Примеры и бенчмарки
Смотрите `examples/` в репозитории:
- `comparison.ino` — примеры с if/else и сравнениями.  
- `float_string.ino` — работа с float и строками.  
- `for_loop.ino` — циклы и примеры мигания.  
- `input_max_min.ino` — ввод и математические функции.  
- `math.ino`, `math2.ino` — математические тесты и бенчмарки.  
- `benchmark.ino` — сравнительный тест производительности между нативным C++ и Xeno VM.
- `bool.ino` — работа с булевыми переменными.

---

## Советы по отладке
- Всегда открывайте Serial (115200) для логов и ввода.  
- Если появляется `CRITICAL ERROR: Stack overflow`, уменьшите сложность выражений или осторожно увеличьте `MAX_STACK_SIZE`.  
- Если команды GPIO не работают — проверьте список разрешённых пинов в `xeno_security.h`.  
- Используйте `printCompiledCode()` для отладки скомпилированного байткода.

---

## Планы
🎯 Планируемые шаги:
- Продолжить активную разработку ядра.  
- Улучшить оптимизации и уменьшить накладные расходы VM.  
- Добавить интеграцию с **XenoOS** и улучшенные инструменты для редактирования `.xeno` файлов.  
- Добавить больше примеров, CI-пайплайнов и шаблонов для PlatformIO.

---

## Участие в проекте
Вклады, проблемы и pull request'ы приветствуются. При внесении изменений:
- Соблюдайте лицензию Apache 2.0 и добавляйте понятные сообщения к коммитам.  
- Делайте небольшие, сфокусированные PR с тестами/примером, когда это возможно.

---

## Лицензия
Проект лицензирован под **Apache License 2.0**. Подробнее см. файл `LICENSE`.

**Xeno Language** — разработчик: **VL_PLAY Games**.
