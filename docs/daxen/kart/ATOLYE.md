# Atölyenin mantığı
Çalışan başvuru: `sayfa/atolye.js` (deneme sayfası). Bir şey burada yazılı değilse oradaki gibi yapılır. Yalnız Araçlar; `#ifdef DX_MUSIC` yolunda hiçbir şey değişmez.

**Adım:** 125 ms (saniyede 8). Işık nabzı adım/2'ye göre: normal, normal, normal, n1, n2, n2, n1, normal.
**Yer:** ekranda y 100-191, x 0-319. Zemin çizgisi 88-89. satır. Yürüme adımı 6,75 piksel.

## Bir karenin kurulması (alttan üste)
1. `gun` ya da lamba kapalıysa `gece`. 2. Kaynak yanıyorsa `kaynak` + `parcak[aşama]`, değilse `parca[aşama]` (yalnız lamba açıkken). 3. `amblem[yanan tüy]` (lamba açıkken). 4. Kapı açıksa `kapi`/`kapig`. 5. Zırh asılıysa `yuva`/`yuvag` + `aski` karesi, x 248: ışıkları açıksa normal, lamba açıkken sönük, karanlıkta gece. 6. Ayak altına 34×2 gölge (renk 1). 7. Daxen. 8. Siluet. 9. Kıvılcım, kaynak noktası (88,36), işlem penceresi, çatlak, konuşma kutusu: kodla.
Yalnız önceki kareyle fark eden kutu basılır.

## Yerler (ayak ortası, x)
Tezgâh 114 · amblem 172 · orta 150-190 · selam 190 (açılış), 212 (sabah) · yuva 248 · kapı 302

## Kare dizileri (kare numarası, adım)
| Hareket | Dizi |
|---|---|
| bekleme `nefes` | 0,0,0,1,2,2,2,1 döner |
| yürüme `yuru` | 0-7 döner; başta ve sonda 1 adım `don` |
| kaynak `kaynak` | 7-15 adım yanar: 0, 2 ışıklı (sıkça 0), 1 karanlık, rastgele; sonra 4 adım ara (1) |
| çekiç `cekic` | 0,1,1,2,2; vuruşta 5 kıvılcım |
| dinleme `dinle` | 0 ×4, 1 ×4 döner |
| düşünme `dusun` | 0 ×6, 1 ×2 döner |
| konuşma `konus` | 0,0,1,1,1,2,2,0,1,1,2,2 döner |
| selam `selam` | 0 ×2, 1 ×5, 2 ×4, 0 ×1 |
| işlem `islem` | 0 ×4, 1 ×4 döner; ton n2, normal, şarj, normal; yanında 32×25 pencere: çubuklar ve ilerleme |
| hata `hata` | ton sönük/normal/sönük birer adım; 0 ×6; (1 ×2, 2 ×2) ×2 kaskına vurur; ışık titreyip gelir; `dinle` ×10 |
| kapanma `kapan` | 0 ×3, 1 ×2, 2 ×5; ton n1, n2, sönük ikişer adım; lamba söner, ton gece. Açılış tersi, ardından selam |
| dokunma | `don` 1, `dikdik` 26 |
| yumruk | `gerin` 0,1,1; `yumruk` 1 (beyaz parlama) + 3; çatlak; `dikdik` 18 |
| şarj | `gerin` 0 sonra 1, ton şarj, ±1 piksel titreme; adım başına +%6, en çok %100 |

## Ne zaman ne yapar
| Durum | Davranış |
|---|---|
| Gündüz, boşta | kaynak 56 adım, çekiç 5, amblem 26, kaynak 40, ortada bekleme 48; döner |
| Kart açıldı | selam, sonra iş |
| Odak sürüyor (`swRunning && cfg.pomodoro`, mola değil) | kaynak 44 adım, çekiç 4, döner. Parça aşaması 1-5, geçen süreye göre. Dokunma yok sayılır |
| Odak bitti (`heroPomoDone` yerine) | parça 5, ambleme yürür, bir tüy yanar, 28 adım bakar. 8'den sonra 1'e döner |
| Uyku saati (22:00) | yuvaya yürür, `aski`, ışık söner, siluet çıkar, kapı x 258'de açılır, gider, kapı kapanır, lamba söner. Kart o saatte açılırsa doğrudan boş atölye |
| Kalkış (07:00) | kapı açılır, lamba yanar, siluet yuvaya yürür, zırhın ışıkları gelir, çıkar, selam |
| Gece dokunma | yuvadaki zırhın ışığı 5 adım yanar |
| Tek dokunuş | işi bırakıp bakar |
| 4 sn içinde 3 dokunuş | yumruk, küçük çatlak |
| 0,4 sn'den uzun basma | şarj; bırakınca tuttuğu kadar büyük çatlak (7-12 sn kalır) |
| Yazı kutusu açıldı | dinler |
| Soru gitti, cevap yok | düşünür |
| Cevap akıyor | konuşur; söz yanındaki kutuda, 6 satırdan uzunsa sayfa sayfa (34 adımda bir) |
| Güncelleme, eşitleme (`otaProgress >= 0` ve ana ekrandaysa) | işlem, yüzdesi `otaProgress` |
| Wi-Fi koptu, SD çıktı, cevap gelmedi | hata, bir kez; aynı neden 10 dakika içinde yinelenmez |
| Yeniden başlatma (`sysRestart`) | kapanma, en çok 2 sn; sonra başlat |

Öncelik: kapanma, konuşma, hata, işlem, odak, uyku, dokunma, boşta. Konuşma odağı ve uykuyu kesebilir, bitince kaldığı yere döner.
Konuşma metni her zaman modelden gelir; hazır cümle yok. Model yoksa hareket eder, susar. "Wi-Fi koptu" gibi bilgi yazıları konuşma değildir.

## Saklananlar (NVS, yeni ad alanı `golge`)
`tuy` u8 yanan tüy, `uyku` u16 dakika (1320), `kalk` u16 dakika (420), `anahtar` metin (yedeğe, günlüğe, buluta yazılmaz), `ad` metin (kişilik metnindeki `{AD}`). Eski `kedi` ad alanına dokunulmaz, müzik modu kullanıyor.
