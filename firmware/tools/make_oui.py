#!/usr/bin/env python3
"""Ağ Radarı'nın üretici tablosu (assets/oui/oui.bin): MAC adresinin ilk 3 baytı (OUI) → üretici ve
cihaz türü tahmini. Varlık paketine girer (tools/make_assets.py, ad "oui"); yazılımda flaş tutmaz.

  python3 tools/make_oui.py <kaynak>    assets/oui/oui.bin'i yeniden üret

Kaynak: IEEE'nin herkese açık OUI kaydı. İki biçim okunur: IEEE'nin oui.csv dosyası ya da Wireshark'ın
derlediği epan/manuf-data.c (aynı kayıttan üretilir). Yalnızca evlerde sık görülen üreticiler alınır;
adlar ve türler aşağıdaki listeden (kısa, Türkçe okunur).

Biçim (küçük uçlu): "OUI1" | u8 üretici sayısı | her üretici: u8 tür, u8 ad boyu, ad (UTF-8) |
u32 kayıt sayısı | kayıtlar (OUI'ye göre artan): 3 bayt OUI (büyük uçlu), u8 üretici sırası.
Türler core/radarcalc.h RK_* ile aynı: 0 bilinmiyor, 1 modem/ağ, 2 telefon, 3 bilgisayar, 4 TV,
5 yazıcı, 6 akıllı ev, 7 oyun konsolu, 8 kamera, 9 hoparlör.
"""
import csv
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(os.path.dirname(HERE), "assets", "oui", "oui.bin")

# (kaynaktaki ad için düzenli ifade, kayıttaki tam ada da bakılır) → (gösterilecek ad, tür)
VENDORS = [
    (r"^Apple", "Apple", 2),
    (r"^Huawei(Techno|Device)", "Huawei", 0),
    (r"^HonorDevice", "Honor", 2),
    (r"^SamsungElect", "Samsung", 2),
    (r"^Xiaomi|^XIAOMI", "Xiaomi", 2),
    (r"^OppoMobile", "Oppo", 2),
    (r"^vivoMobile", "vivo", 2),
    (r"^RealmeChongq", "realme", 2),
    (r"^OnePlus", "OnePlus", 2),
    (r"^MotorolaMobi", "Motorola", 2),
    (r"^Infinixmobil", "Infinix", 2),
    (r"^TecnoMobile", "Tecno", 2),
    (r"^ItelMobile", "itel", 2),
    (r"^TCTmobile", "TCL Alcatel", 2),
    (r"^NothingTechn", "Nothing", 2),
    (r"^MEIZU", "Meizu", 2),
    (r"^Google$", "Google", 0),
    (r"^NestLabs", "Google Nest", 6),
    (r"^AmazonTechno|^BlinkbyAmazo", "Amazon", 6),
    (r"^Intel$", "Intel", 3),
    (r"^Dell$", "Dell", 3),
    (r"^HewlettPacka|^HP$", "HP", 3),
    (r"^Lenovo", "Lenovo", 3),
    (r"^ASUSTek", "Asus", 3),
    (r"^Microsoft$", "Microsoft", 3),
    (r"^AzureWave", "AzureWave", 3),
    (r"^LiteonTechno", "Liteon", 3),
    (r"^HonHaiPrecis", "Foxconn", 3),
    (r"^Raspberry", "Raspberry Pi", 3),
    (r"^Toshiba$", "Toshiba", 3),
    (r"^NVIDIA|^Nvidia", "NVIDIA", 3),
    (r"^LGElectronic|^LgElectronic", "LG", 4),
    (r"^Sony$", "Sony", 4),
    (r"^SonyInteract", "PlayStation", 7),
    (r"^Nintendo", "Nintendo", 7),
    (r"^Skyworth", "Skyworth", 4),
    (r"^VestelElektr", "Vestel", 4),
    (r"^Arcelik", "Arçelik", 4),
    (r"^Hisense|^QingdaoHisen", "Hisense", 4),
    (r"^TCLKingElect|^TCLTechnoly|^TCLNewTechno", "TCL", 4),
    (r"^Roku", "Roku", 4),
    (r"^Grundig", "Grundig", 4),
    (r"^Canon$", "Canon", 5),
    (r"^SeikoEpson", "Epson", 5),
    (r"^Brother", "Brother", 5),
    (r"^Espressif", "Espressif", 6),
    (r"^TuyaSmart", "Tuya", 6),
    (r"^Signify|^PhilipsLight", "Philips Hue", 6),
    (r"^ShellyEurope", "Shelly", 6),
    (r"^Dyson", "Dyson", 6),
    (r"^GDMideaAirCo", "Midea", 6),
    (r"^SiliconLabor", "Silicon Labs", 6),
    (r"^HikvisionDig", "Hikvision", 8),
    (r"^EzvizSoftwar", "Ezviz", 8),
    (r"^Sonos", "Sonos", 9),
    (r"^TpLinkTechno|^TPLink", "TP-Link", 1),
    (r"^zte$", "ZTE", 1),
    (r"^SagemcomBroa", "Sagemcom", 1),
    (r"^FiberhomeTel|^FiberHomeDig", "FiberHome", 1),
    (r"^Arcadyan", "Arcadyan", 1),
    (r"^AskeyCompute", "Askey", 1),
    (r"^Sercomm", "Sercomm", 1),
    (r"^Technicolor|^VantivaUSA", "Technicolor", 1),
    (r"^AirTiesWirel", "AirTies", 1),
    (r"^ZyxelCommuni", "Zyxel", 1),
    (r"^DLink", "D-Link", 1),
    (r"^Netgear", "Netgear", 1),
    (r"^TendaTechnol|^ShenZhenTend", "Tenda", 1),
    (r"^MercusysTech", "Mercusys", 1),
    (r"^Keenetic", "Keenetic", 1),
    (r"^Ubiquiti", "Ubiquiti", 1),
    (r"^Routerboard", "MikroTik", 1),
    (r"^AVM$", "AVM Fritz", 1),
    (r"^GongjinElect", "Gongjin", 1),
    (r"^eero", "eero", 1),
]


def read_source(path):
    """(oui int, kısa ad, tam ad) listesi"""
    out = []
    text = open(path, encoding="utf-8", errors="replace").read()
    if "manuf_oui24_t" in text:
        body = text.split("global_manuf_oui24_table")[1].split("global_manuf_oui28_table")[0]
        for m in re.finditer(r'\{ \{ 0x(..), 0x(..), 0x(..) \}, "([^"]*)",\s*"([^"]*)" \}', body):
            out.append((int(m.group(1) + m.group(2) + m.group(3), 16), m.group(4), m.group(5)))
    else:  # IEEE oui.csv: Registry,Assignment,Organization Name,Organization Address
        for row in csv.reader(text.splitlines()[1:]):
            if len(row) >= 3 and row[0] == "MA-L":
                name = row[2].strip()
                short = re.sub(r"[^A-Za-z0-9]", "", name.title() if name.isupper() else name)[:12]
                out.append((int(row[1], 16), short, name))
    if len(out) < 10000:
        sys.exit("kaynak okunamadı ya da eksik: %d kayıt" % len(out))
    return out


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    rows = read_source(sys.argv[1])
    pats = [re.compile(p) for p, _, _ in VENDORS]
    ent = {}
    for oui, short, full in rows:
        for i, p in enumerate(pats):
            if p.search(short):
                ent[oui] = i
                break
    head = bytearray(b"OUI1") + bytes([len(VENDORS)])
    for _, name, kind in VENDORS:
        b = name.encode()
        head += bytes([kind, len(b)]) + b
    body = bytearray(struct.pack("<I", len(ent)))
    for oui in sorted(ent):
        body += struct.pack(">I", oui)[1:] + bytes([ent[oui]])
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    open(OUT, "wb").write(head + body)
    used = sorted(set(ent.values()))
    print("%d üretici, %d kayıt, %d bayt → %s" % (len(used), len(ent), len(head) + len(body), OUT))
    missing = [VENDORS[i][1] for i in range(len(VENDORS)) if i not in used]
    if missing:
        print("kaynakta bulunamayan: " + ", ".join(missing))


if __name__ == "__main__":
    main()
