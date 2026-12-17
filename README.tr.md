**TR** | [EN](README.md) | [RU](README.ru.md)

# DiscordDirect

Windows üzerinde yalnızca Discord bağlantılarına DPI atlatma işlemleri uygulayan, arka planda servis olarak çalışan GoodbyeDPI tabanlı özel bir sürüm.

- Normal Discord kısayolunuzu kullanırsınız; ayrıca bir uygulama başlatmanız veya konsol açmanız gerekmez.
- Yönetici yetkisi yalnızca kurulum, kaldırma ve güncelleme sırasında istenir.
- DNS ayarları, VPN, proxy, firewall veya diğer ağ ayarları değiştirilmez.
- Discord dışındaki trafik (YouTube, Chrome, Steam, Windows Update, diğer uygulamalar) değiştirilmeden geçirilir.

## Kurulum

PowerShell penceresinde tek komut:

```powershell
irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/install.ps1 | iex
```

Kurulum betiği:

1. Windows sürümünü (Windows 10 1809+ / Windows 11, x64) kontrol eder.
2. Yönetici yetkisi yoksa UAC ile kendini yükseltir.
3. GitHub Releases üzerinden en son kararlı sürümü indirir.
4. Arşivin ve içindeki tüm dosyaların SHA-256 değerlerini `SHA256SUMS.txt` ile doğrular.
5. Dosyaları `%ProgramFiles%\DiscordDirect` klasörüne kurar.
6. `DiscordDirect` Windows servisini otomatik başlangıçlı olarak kaydeder ve başlatır.
7. `%ProgramFiles%\DiscordDirect\bin` klasörünü sistem `PATH` ortamına ekler; böylece `discordirect` komutu yeni terminallerde kullanılabilir.

Kurulum tekrar çalıştırıldığında mevcut servisi durdurup dosyaları günceller.

Rusya'daki ağlar veya DNS zehirlenmesi yaşanan ağlar için Rusya profili kurulumunu kullanın. Kaldırma işlemi ortaktır.

## Kaldırma

```powershell
irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/uninstall.ps1 | iex
```

Kurulumdan sonra terminalden de kaldırabilirsiniz. Onay sorar:

```powershell
discordirect uninstall
```

Kaldırma betiği yalnızca `DiscordDirect` servisini, `%ProgramFiles%\DiscordDirect` klasörünü ve kendi eklediği `PATH` girdisini (`%ProgramFiles%\DiscordDirect\bin`) siler. Diğer GoodbyeDPI kurulumlarına, WinDivert sürücüsüne ve Windows ağ/DNS ayarlarına dokunmaz.

## Güncelleme ve komutlar

Kurulumdan sonra `PATH` değişikliğini alması için yeni bir terminal açın ve şu komutları kullanın:

```powershell
discordirect update    # GitHub Releases'i kontrol et ve en son kararlı sürümü kur
discordirect test      # servis, hostlist, WinDivert, HTTPS ve TCP ping gecikmesini test et
discordirect status    # servis, hostlist ve dosya durumunu göster
discordirect autofix   # dosyaları, servisi, PATH girdisini ve profili onar
discordirect uninstall # [Y/N] sorarak kaldır (-y veya --yes ile sormadan)
discordirect version   # sürüm bilgisini yazdır
discordirect help      # komut yardımını göster
```

- `discordirect update`, kurulu sürümü (`%ProgramFiles%\DiscordDirect\VERSION.txt`) GitHub'daki en son kararlı sürümle karşılaştırır. Daha yeni bir sürüm varsa SHA-256 doğrulaması yapan ve servisi yeniden başlatan kurulum akışını çalıştırır. Etkin Rusya profilini korur. Yönetici yetkisi yalnızca güncelleme gerektiğinde UAC ile istenir. Sürüm zaten güncelse kurulu sürümü yazdırıp çıkar.
- `discordirect test`, `DiscordDirect` servisinin çalıştığını, hostlist'in yüklendiğini, `WinDivert.dll` ve `WinDivert64.sys` dosyalarının bulunduğunu ve `https://discord.com/` ile `https://www.youtube.com/` adreslerine HTTPS isteklerinin başarılı olduğunu kontrol eder. Ayrıca `discord.com`, `gateway.discord.gg`, `cdn.discordapp.com` ve `discord.media` adreslerine TCP 443 bağlantı gecikmesini milisaniye olarak ölçer. Trafiği değiştirmez ve Discord oturum açma testinin yerini tutmaz. Kontroller başarısız olursa `discordirect autofix` önerir.
- `discordirect status` sürüm, servis, hostlist ve dosya bilgilerini yazdırır. Yalnızca servis çalışıyorsa 0 çıkış kodunu döndürür. `discordirect test` yalnızca tüm kontroller geçerse 0 çıkış kodunu döndürür.
- `discordirect autofix`, bozulmuş veya eksik kurulumu onarır: en son kararlı sürümü SHA-256 doğrulamasıyla yeniden kurar, servisi yeniden kaydedip başlatır, `PATH` girdisini düzeltir ve etkin Rusya profilini korur. Gerekirse yönetici yetkisini UAC ile ister.
- `discordirect uninstall`, `[Y/N]` onay sorusu gösterir. Yalnızca `Y`/`y` (veya `E`/`e`) devam eder. Betiklerde soruyu atlamak için `discordirect uninstall -y` veya `--yes` kullanın.
- Mevcut terminaliniz `discordirect` komutunu tanımıyorsa yeni bir terminal açın. Açık olan terminaller `PATH` değişikliğini almaz.

Doğrudan çalıştırılabilir dosyayı da kullanabilirsiniz:

```powershell
& "C:\Program Files\DiscordDirect\DiscordDirect.exe" update
```

## Rusya profili

Upstream GoodbyeDPI'nin Rusya hızlı başlangıcı (`1_russia_blacklist_dnsredir.cmd`), DPI atlatmayı DNS zehirlenmesine karşı Yandex DNS'e 1253 portundan yönlendirme (`77.88.8.8:1253`, `2a02:6b8::feed:0ff:1253`) ve büyük bir Rusya kara listesiyle birleştirir. DiscordDirect hostlist tabanlı tasarımını korur ve Rusya profili ekler: DNS yönlendirmesi yalnızca alan adı Discord hostlist'iyle eşleşen DNS sorgularına uygulanır. Diğer tüm DNS sorguları değiştirilmeden geçer ve Windows DNS ayarları değişmez.

Rusya profilini kurun veya bu profile geçin:

```powershell
irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/install-russia.ps1 | iex
```

Bu komut aynı kurulum betiğini `--russia` servis parametresiyle çalıştırır. Kaldırma ortaktır:

```powershell
# kurulu DiscordDirect 1.2.0+ sürümünden
discordirect uninstall

# veya bağımsız kaldırma betiği
irm https://raw.githubusercontent.com/enswrdev/discorDirect/main/uninstall.ps1 | iex
```

Notlar:

- `discordirect update` ve `discordirect autofix`, `%ProgramFiles%\DiscordDirect\MODE.txt` dosyasını okuyarak etkin profili korur.
- `install.ps1` betiğini Rusya sarmalayıcısı olmadan çalıştırmak standart profile (DNS yönlendirmesi olmadan) geri döner.
- Rusya profili DNS ayrıştırıcı ve filtre derleme testleriyle kapsanmıştır, ancak bir Rusya ISS ağında canlı test edilmemiştir. Farklı ISS davranışı için `discordirect test` ve gerekirse `discordirect autofix` çalıştırın.

## Nasıl çalışır?

DiscordDirect, GoodbyeDPI-Turkey 0.2.3rc3 kaynak kodunu temel alır ve WinDivert üzerinden çalışır.

### Trafik izolasyonu

WinDivert filtresi yalnızca şu paketleri yakalar:

- Giden TCP port 443 paketleri: içeriği TLS handshake kaydı ile başlayanlar (`0x16 0x03`, yani TLS ClientHello).
- Giden TCP port 80 paketleri: içeriği HTTP metodu ile başlayanlar (`GET`, `HEAD`, `POST`, `PUT`, `DELETE`, `CONNECT`, `OPTIONS`).

Standart profilde gelen paketler, UDP/QUIC paketleri, büyük veri paketleri ve diğer portlar hiç yakalanmaz. Rusya profilinde ayrıca giden UDP/53 DNS sorguları ve Yandex DNS'in 1253 portundan gelen yanıtları yakalanır; ancak yalnızca alan adı Discord hostlist'iyle eşleşen DNS sorguları yönlendirilir, diğer DNS paketleri değiştirilmeden geri gönderilir.

Yakalanan bir paket için:

1. TLS ise `ClientHello` içindeki görünür SNI alanı sınır kontrollü bir ayrıştırıcı ile okunur (`src/tls_sni.c`).
2. HTTP ise `Host` başlığı okunur.
3. Alan adı `discord-hosts.txt` listesiyle karşılaştırılır. Eşleşme büyük/küçük harfe duyarsızdır, port ve sondaki nokta normalize edilir; alt alan adları da eşleşir. Eşleşme yalnızca nokta sınırında yapılır: `discord.com` girdisi `cdn.discord.com` ile eşleşir, `notdiscord.com` veya `discord.com.evil.com` ile eşleşmez.

**Eşleşme varsa** Discord bağlantısına şu işlemler uygulanır:

- TCP ClientHello/HTTP isteği 2 baytlık parçalara ayrılarak ters sırada gönderilir (native fragmentation + reverse fragmentation).
- TTL değeri 5 olan sahte paketler gönderilir (GoodbyeDPI Fake Request Mode; GoodbyeDPI-Turkey'in önerdiği `-5 --set-ttl 5` ayarına karşılık gelir). TTL yalnızca eşleşen bağlantılarda kullanılır.

**Eşleşme yoksa** veya SNI/Host okunamıyorsa paket hiçbir değişiklik yapılmadan ve checksum yeniden hesaplanmadan geri gönderilir.

### Devre dışı bırakılan global GoodbyeDPI davranışları

GoodbyeDPI'nin bazı işlemleri tüm bağlantılara uygulanır. DiscordDirect bunları bilerek devre dışı bırakır ve ilgili komut satırı seçeneklerini reddeder:

| GoodbyeDPI özelliği | Neden kullanılmıyor? |
| --- | --- |
| `-q` / QUIC engelleme | UDP 443 üzerindeki tüm QUIC trafiğini hostlist'ten bağımsız olarak düşürür. |
| `-p` / pasif DPI engelleme | Gelen RST/HTTP yönlendirme paketlerini hostname eşleşmesi olmadan düşürür. |
| SYN+ACK pencere boyutu küçültme | Hostname bilgisi TCP el sıkışmasında henüz yoktur; tüm port 80/443 bağlantılarını etkiler. |
| `--dns-addr`, `--dnsv6-addr` | DNS'i küresel olarak yönlendirir. Özel DNS seçenekleri reddedilir; Rusya profili (`--russia`) yalnızca hostlist ile eşleşen Discord DNS sorgularını Yandex DNS'e 1253 portundan yönlendirir. |
| `--allow-no-sni` | SNI tespit edilemeyen bağlantıları Discord sayar. |

Ayrıca DiscordDirect süreç (process) izleme, DLL enjeksiyonu, firewall kuralı, VPN veya proxy kullanmaz. Yalnızca alan adı/hostlist tabanlı WinDivert filtresi kullanır.

### Protokol desteği ve sınırlamalar

- **HTTP / HTTPS / TLS SNI / TCP:** Desteklenir. Hostlist eşleşmesi SNI veya Host başlığından yapılır.
- **UDP / Ses trafiği:** Discord ses akışı UDP üzerinden IP/port ile gider; UDP paketinde hostname yoktur. Bu trafik DiscordDirect tarafından değiştirilmez. Ses sinyalleşmesi (WebSocket/TLS, `*.discord.media`) desteklenen TLS yolundan geçer.
- **QUIC / HTTP/3:** QUIC Initial paketinin TLS ClientHello kısmı şifrelidir (anahtarlar açık DCID'den türetilebilir, ancak GoodbyeDPI bunu çözmez). Bu nedenle QUIC trafiği Discord olarak sınıflandırılamaz ve **hiç değiştirilmez**. Discord masaüstü uygulaması API, gateway ve medya bağlantılarını TCP/TLS üzerinden kullandığında bu filtre kapsamındadır.
- **ECH:** Gerçek sunucu adı şifreli olduğunda yalnızca görünen dış SNI kullanılabilir. Görünür SNI Discord listesiyle eşleşmiyorsa veya SNI yoksa bağlantıya hiç müdahale edilmez.

## Hostlist

`discord-hosts.txt` DiscordDirect ile birlikte kurulur. Bir satırdaki alan adı kendisi ve tüm alt alan adlarıyla eşleşir. Boş satırlar ve `#` ile başlayan yorumlar yok sayılır.

Listede yalnızca Discord'a ait doğrulanmış alan adları bulunur:

- `discord.com`, `discord.gg`, `discordapp.com`, `discordapp.net`, `discord.media`, `discordsays.com`
- `discord-attachments-uploads-prd.storage.googleapis.com` (yalnızca bu belirli yükleme host'u; `googleapis.com` gibi ortak alan adları listeye eklenmez)

`cloudflare.com`, `googleapis.com`, `amazonaws.com` gibi ortak altyapı alan adları bilinçli olarak listeye eklenmemiştir.

Kurulum sonrası liste `%ProgramFiles%\DiscordDirect\discord-hosts.txt` dosyasındadır.

## Tanılama ve günlük kaydı

Varsayılan olarak hiçbir günlük dosyası yazılmaz. Test veya sorun giderme için paket kararlarını kaydetmek üzere:

```powershell
& "C:\Program Files\DiscordDirect\DiscordDirect.exe" --log "$env:TEMP\discorddirect.log"
```

Bu komut yönetici PowerShell gerektirir ve servis çalışırken aynı anda ikinci bir WinDivert örneği açar. Günlük satırları `MATCH tls host=discord.com ...` veya `PASS tls host=www.youtube.com reason=not-in-hostlist` biçimindedir.

Sürüm bilgisi:

```powershell
& "C:\Program Files\DiscordDirect\DiscordDirect.exe" --version
```

## Kaynaktan derleme

Gereksinimler: MinGW-w64 (x86_64) ve WinDivert 2.2.0-D.

```bash
make -C src CPREFIX=x86_64-w64-mingw32- BIT64=1 \
  WINDIVERTHEADERS=../WinDivert-2.2.0-D/include \
  WINDIVERTLIBS=../WinDivert-2.2.0-D/x64 -j4
```

Çıktı: `src/DiscordDirect.exe`. Yanında `WinDivert.dll`, `WinDivert64.sys` ve `discord-hosts.txt` bulunmalıdır.

Birim testleri (Linux/macOS/Windows üzerinde herhangi bir C99 derleyici ile):

```bash
bash tests/run_tests.sh
```

GitHub Actions (`Build and Test DiscordDirect`):

- Hostlist ve TLS SNI/ECH izolasyon birim testlerini çalıştırır.
- Windows x64 için `DiscordDirect.exe` derler.
- Gerçek WinDivert DLL'i ile filtre ifadesinin derlendiğini Windows üzerinde doğrular.
- CLI kontrollerini (`--version`, `version`, `help`) çalıştırır.
- `v*` etiketi ile push edildiğinde GitHub Release oluşturur: `DiscordDirect-win64.zip`, `SHA256SUMS.txt`, `VERSION.txt`, `discord-hosts.txt`.

## Test kapsamı hakkında not

Otomatik testler hostlist eşleşme kurallarını, TLS SNI ayrıştırmayı, ECH/SNI olmayan durumların atlanmasını ve WinDivert filtre ifadesinin derlenmesini doğrular. Canlı ağ testi yapılan bir ISS ortamında `discord.com` eşleşirken `youtube.com`, Cloudflare ve Google bağlantılarının değiştirilmediği paket günlüğünde doğrulanmıştır. Farklı ISS'lerin DPI davranışı değişebilir; Superonline gibi bazı ağlarda farklı TTL değeri gerekebilir (`--set-ttl 3` gibi). Discord uygulamasının uçtan uca oturum açma testi hedef ağda ayrıca denenmelidir. Rusya DNS profili QNAME ayrıştırma, hostlist izolasyonu ve WinDivert filtre derleme testleriyle kapsanmıştır, ancak bir Rusya ISS ağında canlı test edilmemiştir.

## Lisans ve kaynak

Bu proje [GoodbyeDPI-Turkey](https://github.com/cagritaskn/GoodbyeDPI-Turkey) 0.2.3rc3 sürümünü temel alır; o proje de [GoodbyeDPI](https://github.com/ValdikSS/GoodbyeDPI) projesine dayanır. Orijinal lisans ve telif bildirimleri `LICENSE` dosyasında korunmuştur. Ayrıntılar için `LICENSE` ve `docs/Upstream-README.md` dosyalarına bakın.
