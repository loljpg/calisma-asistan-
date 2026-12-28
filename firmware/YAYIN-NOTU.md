## Daxen'in elleri (28 Aralık 2026)

Daxen artık kartın terminalini kendisi kullanıyor. Ayrıntı: [docs/daxen.md](https://github.com/loljpg/calisma-asistan-/blob/main/docs/daxen.md)

- **İşini söyle, yapsın:** "sabah yediye alarm kur", "10 dakika say", "fatura işini bitirdim", "not al: …", "dolar kaç", "internet neden
  yavaş". Çalışan komut ve sonucu sohbette görünür.
- **Senin onayın kalır:** not okuma, yedek alma ve bir adrese ping gibi işlerde önce ekranda sorar. Yeniden başlatma, silme ve PIN
  isteyen işleri Daxen kendi başına geçemez.
- **Google'a giden çıktıda** ağ adı, e-posta, IP, MAC ve anahtar silinir.
- **Telefonsuz plan:** planlara dokunup **Bitti** diyebilirsin, vakti geçenler o gün listede kalır, Yapılacaklar aynı ekranda. İnternet
  yokken başlıkta "çevrimdışı" yazar, planlar çalışır.
- Terminal'e aynı gündelik komutlar geldi (`help`). `screenshot 5` artık gerçekten 5 saniye bekliyor.
- Müzik oturumunun çalışan kodu değişmedi.

### Kartta denenmedi
Hiçbiri gerçek kartta çalıştırılmadı. Google'a gerçek bir soru da sorulmadı: modelin komutları doğru yazıp yazmadığı ancak senin
anahtarınla anlaşılır.

### İlk neye bakılacak
1. Anahtar girili, Wi-Fi bağlıyken "10 dakikalık sayaç kur" yaz: altta mavi `> sayac kur 10 dk` satırı çıkmalı ve Saat'te sayaç işlemeli.
2. "Hava nasıl" yaz: önce `> hava`, birkaç saniye sonra Daxen'in sözü gelmeli. İki istek attığı için ilk cevaptan yavaştır.
3. "Yeniden başlat" yaz: kart kendi onay penceresini açmalı.
4. Komut yerine yalnız laf ediyorsa ya da ekranda `KOMUT` yazısı görünüyorsa ekran görüntüsünü gönder.

---
