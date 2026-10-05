# CS2 External Optimizer: Night Sprint Backlog

- [x] 1. VAC Safety Audit & Architecture Check
  - [x] Проверить кодовую базу: исключить любые опасные вызовы (WriteProcessMemory, OpenProcess с правами PROCESS_ALL_ACCESS, инъекции DLL, хуки драйверов).
  - [x] Оптимизатор должен быть на 100% внешним (external / system-level tweaks only: приоритеты ОС, реестр, память, конфиги).
  - [x] Эмпирический аудит IAT PE-заголовка: 0 из 21 запрещенных инъекционных API.
  - [x] Handle Rights: вызовы OpenProcess ограничены исключительно флагами `PROCESS_SET_INFORMATION (0x0200)` и `PROCESS_QUERY_LIMITED_INFORMATION (0x1000)`.

- [x] 2. Windows Timer Resolution & Latency Module
  - [x] Реализовать модуль переключения системного таймера на 0.5 ms (NtSetTimerResolution / timeBeginPeriod) во время работы игры для минимизации input lag (`src/core/SystemTimer.hpp/.cpp`).
  - [x] Реализовать динамическое отслеживание активного окна CS2 (`GetForegroundWindow()`) — таймер переключается на 0.5 ms только в фокусе игры.
  - [x] Реализовать автоматический сброс таймера к дефолту ОС при выходе из CS2 или Alt-Tab.

- [x] 3. CPU Core Affinity & Priority Manager
  - [x] Реализовать детект процесса cs2.exe (`src/core/CpuAffinity.hpp/.cpp`).
  - [x] Автоматически задавать High Priority для процесса (`HIGH_PRIORITY_CLASS`) с безопасным возвратом.
  - [x] Оптимизация ядер: маппинг на быстрые P-cores (для Intel 12-14th gen Hybrid) и изоляция CCD0 (3D V-Cache) для AMD Ryzen X3D (7900X3D, 7950X3D).
  - [x] Защита от деградации на Ryzen: исключение вредного флага `-threads` для одночиплетных и X3D архитектур.

- [x] 4. RAM / Standby List Cleaner & Auto-ISLC
  - [x] Реализовать безопасный сброс Standby List через недокументированный нативный API `NtSetSystemInformation(SystemMemoryListInformation, MemoryEmptyWorkingSets)` (`src/core/MemoryCleaner.hpp/.cpp`).
  - [x] Реализовать очистку Working Set сторонних процессов с безусловным иммунитетом `cs2.exe`, `dwm.exe` и периферийных драйверов.
  - [x] Фоновый цикл Auto-ISLC: проверка каждые 30 секунд, очистка при падении свободной памяти ниже 1.5 ГБ.

- [x] 5. Autoexec & Launch Options Generator & Steam Audio
  - [x] Добавить генератор оптимального `cs2_fps_boost.cfg` под актуальный билд CS2 (`src/core/ConfigGenerator.hpp/.cpp`).
  - [x] Сетевые параметры саб-тика: `cl_net_buffer_ticks 0`, `rate 1000000`.
  - [x] Разгрузка аудио-движка Steam Audio: `snd_headphone_eq 1`, `snd_steamaudio_enable_perspective_correction 0`, `snd_mixahead 0.011`.
  - [x] Сформировать готовый адаптивный список параметров запуска без жесткого `-threads` (-high, -novid, -nojoy, -forcenovsync, +exec cs2_fps_boost.cfg).

- [x] 6. Network Stack & Sub-Tick Optimizer
  - [x] Отключение алгоритма Нейгла: `TCPNoDelay=1`, `TcpAckFrequency=1` для всех сетевых интерфейсов (`src/core/NetworkOptimizer.hpp/.cpp`).
  - [x] Снятие сетевого троттлинга Windows: `NetworkThrottlingIndex=0xFFFFFFFF`, `SystemResponsiveness=0` в реестре.
  - [x] Реализация безопасного 1-клик отката сетевых настроек к системным значениям по умолчанию.

- [x] 7. Windows DWM & 1% Low Tweaks
  - [x] Отключение `GameBarPresenceWriter` через WinRT регистрацию (`WindowsTweaks.hpp/.cpp`).
  - [x] Оптимизация квантов планировщика: `Win32PrioritySeparation = 0x26` (38 dec).
  - [x] Core Unparking: `powercfg` sub_processor `CPMINCORES 100%`.
  - [x] Отключение полноэкранной оптимизации (FSO) через AppCompatFlags.

- [x] 8. 1-Click GUI Profiles & Architecture
  - [x] Профиль «Турнир / Киберспорт (Zero Latency)»: чистые текстуры, Frame Gen OFF, 0.5 ms таймер, саб-тик и аудио твики.
  - [x] Профиль «Экстремальный FPS (Potato Boost)»: экстремальный LOD, FSR Performance, Frame Gen x2/x3.
  - [x] Кнопка 1-клик глобального отката системы (Global Restore Defaults).

- [x] 9. Error Handling, Comprehensive Unit & Empirical Tests
  - [x] 186/186 тестов E2E в `tests/e2e` успешно пройдены.
  - [x] Эмпирический C++ стресс-тест памяти (`test_challenger1_m1_empirical.py` + `test_m1_cxx_stress.exe`): 100% сохранение working set `cs2.exe`.
  - [x] Аудит безопасности дескрипторов ядра: `0x0200` и `0x1100` гарантируют 0% доступа к памяти (GetLastError=5 / Access Denied).
  - [x] Собрана итоговая сводка и отчетность спринта в `SPRINT_REPORT.md`.