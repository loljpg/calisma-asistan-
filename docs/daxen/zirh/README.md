Çizimleri üreten model. Python 3, numpy, Pillow ve gcc ister.

```
gcc -Ofast -march=native -w -o z z.c -lm -lpthread
python3 uretim.py   # out2/golge.bin, PNG'ler, meta.json (4 çekirdekte 2 dakika)
python3 yakin.py    # /tmp/y.png, /tmp/y2.png: yakın bakış
```
Yeni poz `poz.py` içindeki `K` tablosuna eklenir.
