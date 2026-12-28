# golge.bin biçimi (DXG1, sürüm 1)
138.521 bayt, sayılar küçük uçlu. Üreten: `zirh/uretim.py`. Okuyan başvuru kodu: `golge_oku.h` (bilgisayarda sınandı: `sina.cpp`, üç sahne asıl çizimle birebir; `beklenen-sahneler.png`).

| Yer | İçerik |
|---|---|
| 0 | "DXG1", u8 sürüm = 1, u8 hareket sayısı (19), u8 kare sayısı (51), u8 yama sayısı (10) |
| 8 | u16[16] RGB565 palet. 0 saydam (yalnız karakterde), 1-10 koyudan açığa gri, 11-15 mavi |
| 40 | hareketler, 12 bayt: ad[8] (NUL dolu), u16 ilk kare, u16 kare sayısı |
| 268 | kareler, 8 bayt: u8 w, u8 h, i8 ox, u8 oy, u32 veri yeri |
| 676 | yamalar, 20 bayt: ad[8], u16 x, u16 y, u16 w (bir bölümün eni), u8 h, u8 bölüm sayısı, u32 veri yeri |
| 876 | veriler |

- Veri: satır satır, satır (w+1)/2 bayt, 4 bit, **üst yarım bayt önce** (yazı tipleriyle aynı). Sıkıştırma yok.
- Karakter karesi: ayak ortası x ise sol kenarı x + ox; üst kenarı şeridin oy'uncu satırı. Hepsi **sola** bakar (`ayuru`, `adur` sağa); sağa yürürken aynalanır: piksel = x - ox - 1 - i.
- En büyük kare 1.978 bayt: tek okumayla 2 KB'lik tampona alınabilir.
- Yamalar 320×92 şeridin koordinatında, saydam yeri yok: `gun`, `gece` zemin · `kaynak` kaynak ışığı vurmuş sol yarı · `parca`, `parcak` iş parçası 6 aşama (ışıksız, ışıklı) · `amblem` 9 aşama (0-8 yanan tüy) · `kapi`, `kapig` açık kapı (gündüz, gece) · `yuva`, `yuvag` askısız yuva (zırh asılıyken).
- Palet tabloları (`GOLGE_TON`): normal, n1, n2 (ışık nabzı), sönük, gece, şarj. Yeni kare değil, 16 sayılık çevirme.

SD'deki varlık paketine `golge` adıyla yalnız ilk 73.543 baytı girer (tablolar ve kareler). Zemin ve yamalar yazılımın içindedir: `tools/make_assets.py` onları 8×4'lük karolara böler, aynı karoyu bir kez yazar (`src/os/golge_veri.h`). Paket ~224 KB; sürüm değiştiği için kart yeniden indirir.
