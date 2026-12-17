[TR](README.tr.md) | [EN](README.md) | **RU**

# DiscordDirect

Специальная версия на основе GoodbyeDPI для Windows: служба работает в фоне и применяет обход DPI только к подключениям Discord.

- Используйте обычный ярлык Discord; запускать дополнительное приложение или открывать консоль не нужно.
- Права администратора запрашиваются только при установке, удалении и обновлении.
- DNS-настройки, VPN, прокси, брандмауэр и другие сетевые настройки не изменяются.
- Трафик не для Discord (YouTube, Chrome, Steam, Windows Update, другие приложения) проходит без изменений.

## Установка

Одна команда в окне PowerShell:

```powershell
irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/install.ps1 | iex
```

Что делает установщик:

1. Проверяет версию Windows (Windows 10 1809+ / Windows 11, x64).
2. Запрашивает повышение прав через UAC, если прав администратора нет.
3. Скачивает последнюю стабильную версию из GitHub Releases.
4. Проверяет SHA-256 архива и каждого файла внутри по `SHA256SUMS.txt`.
5. Устанавливает файлы в `%ProgramFiles%\DiscordDirect`.
6. Регистрирует и запускает службу Windows `DiscordDirect` с автоматическим запуском.
7. Добавляет `%ProgramFiles%\DiscordDirect\bin` в системный `PATH`, чтобы команда `discordirect` была доступна в новых терминалах.

Повторный запуск установщика останавливает существующую службу и обновляет файлы.

Для сетей в России или сетей с подменой DNS используйте установщик российского профиля, описанный ниже. Удаление общее для обоих профилей.

## Удаление

```powershell
irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/uninstall.ps1 | iex
```

После установки можно удалить и из терминала. Команда запросит подтверждение:

```powershell
discordirect uninstall
```

Удаляются только служба `DiscordDirect`, папка `%ProgramFiles%\DiscordDirect` и собственная запись в `PATH` (`%ProgramFiles%\DiscordDirect\bin`). Другие установки GoodbyeDPI, драйвер WinDivert и сетевые/DNS-настройки Windows не затрагиваются.

## Обновление и команды

После установки откройте новый терминал, чтобы он получил обновлённый `PATH`, и используйте:

```powershell
discordirect update    # проверить GitHub Releases и установить последнюю стабильную версию
discordirect test      # проверить службу, hostlist, файлы WinDivert, HTTPS и задержку TCP ping
discordirect status    # показать состояние службы, hostlist и файлов
discordirect autofix   # восстановить файлы, службу, запись PATH и активный профиль
discordirect uninstall # спросить [Y/N] и удалить DiscordDirect (-y или --yes — без вопроса)
discordirect version   # показать версию
discordirect help      # показать справку по командам
```

- `discordirect update` сравнивает установленную версию (`%ProgramFiles%\DiscordDirect\VERSION.txt`) с последним стабильным релизом GitHub. Если есть более новая версия, запускается установка с проверкой SHA-256 и перезапуском службы. Активный российский профиль сохраняется. Права администратора запрашиваются через UAC только при необходимости обновления. Если версия уже актуальна, команда печатает её и завершается.
- `discordirect test` проверяет, что служба `DiscordDirect` запущена, hostlist загружается, файлы `WinDivert.dll` и `WinDivert64.sys` существуют, а HTTPS-запросы к `https://discord.com/` и `https://www.youtube.com/` успешны. Также измеряется задержка TCP-подключения к порту 443 для `discord.com`, `gateway.discord.gg`, `cdn.discordapp.com` и `discord.media` в миллисекундах. Трафик не изменяется; тест не заменяет полную проверку входа в Discord. При ошибке команда предлагает `discordirect autofix`.
- `discordirect status` печатает версию, состояние службы, hostlist и файлов. Код выхода 0 только если служба запущена. `discordirect test` возвращает 0 только если все проверки прошли.
- `discordirect autofix` восстанавливает повреждённую или неполную установку: переустанавливает последнюю стабильную версию с проверкой SHA-256, заново регистрирует и запускает службу, восстанавливает запись `PATH` и сохраняет активный российский профиль. При необходимости запрашивает права администратора через UAC.
- `discordirect uninstall` показывает запрос `[Y/N]`. Продолжает только `Y`/`y` (или `E`/`e`). Для скриптов без вопроса используйте `discordirect uninstall -y` или `--yes`.
- Если текущий терминал не узнаёт команду `discordirect`, откройте новый терминал. Уже открытые терминалы не получают изменения `PATH`.

Можно вызывать исполняемый файл напрямую:

```powershell
& "C:\Program Files\DiscordDirect\DiscordDirect.exe" update
```

## Российский профиль

Быстрый запуск GoodbyeDPI для России (`1_russia_blacklist_dnsredir.cmd`) объединяет обход DPI с перенаправлением DNS на серверы Yandex по порту 1253 (`77.88.8.8:1253`, `2a02:6b8::feed:0ff:1253`) для защиты от подмены DNS и с большим российским чёрным списком. DiscordDirect сохраняет свою модель hostlist и добавляет российский профиль: DNS перенаправляется только для запросов, имя домена в которых совпадает с hostlist Discord. Все остальные DNS-запросы проходят без изменений, а настройки DNS Windows не меняются.

Установить или переключиться на российский профиль:

```powershell
irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/install-russia.ps1 | iex
```

Эта команда запускает тот же установщик с аргументом службы `--russia`. Удаление общее:

```powershell
# из установленного DiscordDirect 1.2.0+
discordirect uninstall

# или отдельным установщиком удаления
irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/uninstall.ps1 | iex
```

Примечания:

- `discordirect update` и `discordirect autofix` сохраняют активный профиль, читая `%ProgramFiles%\DiscordDirect\MODE.txt`.
- Запуск `install.ps1` без российского установщика переключает обратно на стандартный профиль (без перенаправления DNS).
- Российский профиль покрыт тестами разбора DNS-запросов и компиляции фильтра WinDivert, но не проверялся в реальной сети российского провайдера. При нестандартном поведении провайдера запустите `discordirect test` и при необходимости `discordirect autofix`.

## Как это работает

DiscordDirect основан на исходном коде GoodbyeDPI-Turkey 0.2.3rc3 и работает через WinDivert.

### Изоляция трафика

Фильтр WinDivert перехватывает только следующие пакеты:

- Исходящие пакеты TCP на порт 443, данные которых начинаются с записи рукопожатия TLS (`0x16 0x03`, то есть TLS ClientHello).
- Исходящие пакеты TCP на порт 80, данные которых начинаются с HTTP-метода (`GET`, `HEAD`, `POST`, `PUT`, `DELETE`, `CONNECT`, `OPTIONS`).

В стандартном профиле входящие пакеты, UDP/QUIC-пакеты, большие пакеты данных и другие порты не перехватываются. В российском профиле дополнительно перехватываются исходящие DNS-запросы UDP/53 и ответы Yandex DNS с порта 1253, но перенаправляются только DNS-запросы с именем из hostlist Discord; остальные DNS-пакеты возвращаются без изменений.

Для перехваченного пакета:

1. Для TLS видимое поле SNI в `ClientHello` читается безопасным парсером с проверкой границ (`src/tls_sni.c`).
2. Для HTTP читается заголовок `Host`.
3. Имя домена сравнивается со списком `discord-hosts.txt`. Сравнение не зависит от регистра; порт и завершающая точка нормализуются; поддомены тоже совпадают. Совпадение проверяется только по границе метки: `discord.com` совпадает с `cdn.discord.com`, но не с `notdiscord.com` и не с `discord.com.evil.com`.

**При совпадении** к подключению Discord применяются:

- TCP ClientHello/HTTP-запрос делится на фрагменты по 2 байта и отправляется в обратном порядке (native fragmentation + reverse fragmentation).
- Отправляются поддельные пакеты с TTL 5 (режим Fake Request Mode GoodbyeDPI; аналогично `-5 --set-ttl 5`, рекомендуемому GoodbyeDPI-Turkey). TTL используется только для совпавших подключений.

**При отсутствии совпадения** или если SNI/Host прочитать не удалось, пакет возвращается без изменений и без пересчёта контрольных сумм.

### Отключённое глобальное поведение GoodbyeDPI

Некоторые функции GoodbyeDPI действуют на все подключения. DiscordDirect намеренно отключает их и отклоняет соответствующие параметры командной строки:

| Функция GoodbyeDPI | Почему не используется |
| --- | --- |
| `-q` / блокировка QUIC | Сбрасывает весь QUIC-трафик UDP 443 независимо от hostlist. |
| `-p` / пассивная блокировка DPI | Сбрасывает входящие RST/HTTP-редиректы без совпадения имени хоста и затрагивает все подключения. |
| Уменьшение размера окна SYN+ACK | Во время TCP-рукопожатия имя хоста ещё неизвестно; затрагивает все подключения на портах 80/443. |
| `--dns-addr`, `--dnsv6-addr` | Перенаправляет DNS глобально. Пользовательские параметры DNS отклоняются; российский профиль (`--russia`) перенаправляет только DNS-запросы Discord из hostlist на Yandex DNS через порт 1253. |
| `--allow-no-sni` | Считает подключения без обнаруженного SNI подключениями Discord. |

DiscordDirect также не использует отслеживание процессов, внедрение DLL, правила брандмауэра, VPN или прокси. Используется только фильтр WinDivert по доменам/hostlist.

### Поддержка протоколов и ограничения

- **HTTP / HTTPS / TLS SNI / TCP:** Поддерживается. Совпадение с hostlist определяется по SNI или заголовку Host.
- **UDP / голосовой трафик:** Голосовой трафик Discord идёт по UDP с IP/портом, в UDP-пакете нет имени хоста. Этот трафик DiscordDirect не изменяет. Сигнализация голоса (WebSocket/TLS, `*.discord.media`) использует поддерживаемый путь TLS.
- **QUIC / HTTP/3:** Часть TLS ClientHello в пакете QUIC Initial зашифрована (ключи можно вывести из открытого DCID, но GoodbyeDPI не расшифровывает его). Поэтому QUIC-трафик нельзя отнести к Discord, и он **никогда не изменяется**. Когда настольное приложение Discord использует TCP/TLS для API, gateway и медиа-подключений, они попадают под этот фильтр.
- **ECH:** Если реальное имя сервера зашифровано, используется только видимый внешний SNI. Если видимый SNI не совпадает со списком Discord или отсутствует, подключение не затрагивается.

## Hostlist

`discord-hosts.txt` устанавливается вместе с DiscordDirect. Домен в строке совпадает с самим собой и всеми поддоменами. Пустые строки и комментарии, начинающиеся с `#`, игнорируются.

В списке только проверенные домены Discord:

- `discord.com`, `discord.gg`, `discordapp.com`, `discordapp.net`, `discord.media`, `discordsays.com`
- `discord-attachments-uploads-prd.storage.googleapis.com` (только этот конкретный хост загрузки; общие домены вроде `googleapis.com` не добавляются)

Общие инфраструктурные домены, такие как `cloudflare.com`, `googleapis.com` и `amazonaws.com`, намеренно отсутствуют в списке.

После установки список находится в `%ProgramFiles%\DiscordDirect\discord-hosts.txt`.

## Диагностика и журнал

По умолчанию файл журнала не создаётся. Чтобы записывать решения по пакетам для теста или поиска проблем:

```powershell
& "C:\Program Files\DiscordDirect\DiscordDirect.exe" --log "$env:TEMP\discorddirect.log"
```

Команде нужен PowerShell с правами администратора; при работающей службе открывается второй экземпляр WinDivert. Строки журнала выглядят как `MATCH tls host=discord.com ...` или `PASS tls host=www.youtube.com reason=not-in-hostlist`.

Информация о версии:

```powershell
& "C:\Program Files\DiscordDirect\DiscordDirect.exe" --version
```

## Сборка из исходников

Требования: MinGW-w64 (x86_64) и WinDivert 2.2.0-D.

```bash
make -C src CPREFIX=x86_64-w64-mingw32- BIT64=1 \
  WINDIVERTHEADERS=../WinDivert-2.2.0-D/include \
  WINDIVERTLIBS=../WinDivert-2.2.0-D/x64 -j4
```

Результат: `src/DiscordDirect.exe`. Рядом должны быть `WinDivert.dll`, `WinDivert64.sys` и `discord-hosts.txt`.

Модульные тесты (любой компилятор C99 в Linux/macOS/Windows):

```bash
bash tests/run_tests.sh
```

GitHub Actions (`Build and Test DiscordDirect`):

- Запускает модульные тесты hostlist и изоляции TLS SNI/ECH/DNS.
- Собирает `DiscordDirect.exe` для Windows x64.
- Проверяет в Windows компиляцию фильтров WinDivert (обычного и российского) с реальной DLL WinDivert.
- Проверяет CLI (`--version`, `version`, `help`).
- При пуше тега `v*` создаёт GitHub Release: `DiscordDirect-win64.zip`, `SHA256SUMS.txt`, `VERSION.txt`, `discord-hosts.txt`.

## Примечание об охвате тестов

Автотесты проверяют правила hostlist, разбор TLS SNI, пропуск ECH/отсутствующего SNI, разбор DNS QNAME для российского профиля и компиляцию фильтров WinDivert. При живом тесте в сети одного турецкого провайдера `discord.com` совпадал, а подключения `youtube.com`, Cloudflare и Google оставались без изменений в журнале пакетов. Поведение DPI зависит от провайдера; в некоторых сетях, например Superonline, может понадобиться другое значение TTL (`--set-ttl 3`). Полную проверку входа в приложение Discord нужно проводить отдельно в целевой сети. Российский DNS-профиль покрыт тестами разбора QNAME, изоляции hostlist и компиляции фильтра WinDivert, но не проверялся в реальной сети российского провайдера.

## Лицензия и источники

Проект основан на [GoodbyeDPI-Turkey](https://github.com/cagritaskn/GoodbyeDPI-Turkey) 0.2.3rc3, который, в свою очередь, основан на [GoodbyeDPI](https://github.com/ValdikSS/GoodbyeDPI). Оригинальная лицензия и уведомления об авторских правах сохранены в `LICENSE`. Подробности — в `LICENSE` и `docs/Upstream-README.md`.
