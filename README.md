# Üretici–Tüketici Sistemi ve Kilitlenme Algılama

Sakarya Üniversitesi, Bilgisayar Mühendisliği, İşletim Sistemleri dersi projesi (2026–2027 Güz).

## Derleme ve çalıştırma

```bash
make
```

```bash
./pc_sim configs/ornek.txt
```

Seçenekler: `./pc_sim <yapılandırma> [-q] [-l günlük.log] [-s sonuç.csv]`

| Seçenek | Anlamı |
|---|---|
| `-q` | Ayrıntılı olayları ekrana basmaz (kilitlenme raporu ve özet yine basılır) |
| `-l` | Tüm olayları dosyaya yazar |
| `-s` | Özet ölçümleri CSV dosyasına ekler |

Tüm deneyler (9 × 60 sn) ve örnek çıktı:

```bash
make experiments
```

Gereksinim: POSIX iş parçacıklarını destekleyen bir sistem ve C11 derleyicisi. macOS (Apple clang) üzerinde denenmiştir.

## Yapılandırma dosyası

```
A[22]        // A tamponu, 22 öğelik
B[12]
t:20         // çalışma süresi (saniye)
P1>A         // üretici
A>C1         // tüketici
B>C3>A       // B'den tüketip A'ya üreten aktarıcı
P1:2         // aralık / süre (milisaniye)
C1:2
C3:2
```

İsteğe bağlı ayarlar: `lock:safe|nested`, `recovery:on|off`, `check:<ms>`, `delay:<ms>`.

## Deney dosyaları

| Dosya | İçerik |
|---|---|
| `deney1_dusuk_yuk.txt` | 2 üretici, 2 tüketici, A[6] |
| `deney2_yuksek_yuk.txt` | 10 üretici, 10 tüketici, A[20] |
| `deney3_kilitlenme.txt` | 4 üretici, 5 tüketici, zıt sırada kilit, kurtarma açık |
| `deney3b_kurtarmasiz.txt` | Aynısı, kurtarma kapalı |
| `deney3c_denetim5.txt`, `deney3d_denetim100.txt` | Ek: denetim aralığının etkisi |
| `deney4_darbogaz.txt` | Yavaş üreticiler (50 ms) |
| `deney5_dongusel.txt` | A → B → A döngüsel veri akışı |
| `deney5b_icice.txt` | Aynısı, iç içe kilitlerle |
| `ek_tampon_kilitlenmesi.txt` | Ek: kilit içermeyen (dolu tampon) kilitlenmesi |

## Dizin düzeni

```
Makefile, README.md
src/            main, config, buffer, sync, producer, consumer,
                deadlock, logger, metrics
src/common/     utils
configs/        yapılandırma dosyaları
scripts/        deney betiği
outputs/        terminal çıktıları ve sonuclar.csv
docs/           REPORT.pdf
```
