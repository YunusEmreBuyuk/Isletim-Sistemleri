#!/bin/sh
# Tüm deneyleri (her biri 60 sn) sırayla çalıştırır.
# Sonuçlar outputs/ altına yazılır.
set -e
cd "$(dirname "$0")/.."
make
mkdir -p outputs/logs
CSV=outputs/sonuclar.csv
echo "deney,sure_sn,uretilen,tamamlanan,verim,aktarma,oge_bekleme_ms,bloke_ms,kilit_ms,dolu_ms,bos_ms,cpu_yuzde,cekisme_yuzde,kilitlenme,kilitlenme_dk,ilk_kilitlenme_sn,atilan" > "$CSV"
for f in configs/deney*.txt; do
    n=$(basename "$f" .txt)
    echo ">>> $n"
    ./pc_sim "$f" -q -l "outputs/logs/$n.log" -s "$CSV" > "outputs/$n.txt"
done
echo ">>> ornek (ayrıntılı terminal çıktısı)"
./pc_sim configs/ornek.txt > outputs/ornek_terminal.txt
echo "Bitti: $CSV"
