// DAXEN VANE piyasa geçidi · saf yardımcılar (ağ yok; test/piyasa.test.mjs sınar).
// Kaynakların yanıtlarını ayrıştırır ve masa saatinin okuduğu satır biçimini üretir.
//
// Biçim (UTF-8, satır sonu \n, alanlar sekmeyle ayrılır; ayrıntı docs/piyasa.md):
//   DXP  1  <unix sn>                                  ilk satır
//   G    <grup kimliği>  <başlık>                       grup başlar
//   I    <kod> <ad> <fiyat> <değişim %> <birim> <eğri süresi> <eğri> <ekler>
//   E    <kaynak> <hata>                               alınamayan kaynak
// eğri: en çok 32 nokta, her biri SPARK_ABC'de 0..63; ekler: "a=b;c=d".

export const SPARK_ABC = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-_';
export const SPARK_N = 32;

const finite = (x) => typeof x === 'number' && Number.isFinite(x);

// Seriyi n noktaya indirger (her parçanın son değeri: kapanışa sadık) ve 0..63'e ölçekler.
export function spark(values, n = SPARK_N) {
  const v = (values || []).filter(finite);
  if (v.length < 2) return { s: '', lo: null, hi: null };
  let pts = v;
  if (v.length > n) {
    pts = [];
    for (let i = 0; i < n; i++) pts.push(v[Math.round(((i + 1) * v.length) / n) - 1]);
  }
  const lo = Math.min(...pts), hi = Math.max(...pts);
  const span = hi - lo;
  const s = pts.map((x) => SPARK_ABC[span > 0 ? Math.round(((x - lo) / span) * 63) : 32]).join('');
  return { s, lo, hi };
}

// Fiyat: büyüklüğe göre ondalık; gereksiz sondaki sıfırlar atılmaz (masa saati olduğu gibi yazar).
export function num(x) {
  if (!finite(x)) return '';
  const a = Math.abs(x);
  const d = a >= 1000 ? 2 : a >= 10 ? 3 : a >= 1 ? 4 : 6;
  return x.toFixed(d);
}
export function pct(x) {
  return finite(x) ? x.toFixed(2) : '';
}

const clean = (s) => String(s ?? '').replace(/[\t\r\n]+/g, ' ').trim();

export function line(it) {
  const ex = Object.entries(it.ex || {})
    .filter(([, v]) => v !== '' && v !== null && v !== undefined)
    .map(([k, v]) => `${k}=${typeof v === 'number' && !Number.isInteger(v) ? num(v) : clean(v)}`)
    .join(';');
  return ['I', clean(it.kod), clean(it.ad), num(it.fiyat), pct(it.deg), clean(it.birim), clean(it.sure), it.egri || '', ex].join('\t');
}

export function render(groups, errors, now = Date.now()) {
  const out = [`DXP\t1\t${Math.floor(now / 1000)}`];
  for (const g of groups) {
    if (!g.items.length) continue;
    out.push(`G\t${g.id}\t${clean(g.ad)}`);
    for (const it of g.items) out.push(line(it));
  }
  for (const e of errors) out.push(`E\t${clean(e.kaynak)}\t${clean(e.hata).slice(0, 80)}`);
  return out.join('\n') + '\n';
}

// ?fon=HVT,TTE → ["HVT","TTE"] (TEFAS kodları 3 harf/rakam; en çok 6: TEFAS dakikada birkaç istekten sonra bekletir)
export function parseFonParam(q) {
  const out = [];
  for (const p of String(q || '').toUpperCase().split(/[,;\s]+/)) {
    if (/^[A-Z0-9]{2,5}$/.test(p) && !out.includes(p)) out.push(p);
    if (out.length >= 6) break;
  }
  return out;
}

// --- Yahoo v8 chart ---
// Dönen: { fiyat, onceki, kapanislar[], t (sn), kapali }
export function parseYahoo(j, nowSec = Date.now() / 1000) {
  const r = j?.chart?.result?.[0];
  if (!r?.meta) throw new Error(j?.chart?.error?.description || 'yanıt boş');
  const m = r.meta;
  const fiyat = m.regularMarketPrice;
  if (!finite(fiyat)) throw new Error('fiyat yok');
  const kapanislar = (r.indicators?.quote?.[0]?.close || []).filter(finite);
  const onceki = finite(m.chartPreviousClose) ? m.chartPreviousClose : finite(m.previousClose) ? m.previousClose : null;
  const reg = m.currentTradingPeriod?.regular;
  const kapali = reg && finite(reg.start) && finite(reg.end) ? !(nowSec >= reg.start && nowSec < reg.end) : false;
  return { fiyat, onceki, kapanislar, t: m.regularMarketTime || null, kapali };
}

// --- Binance ---
export function parseBinanceTickers(arr) {
  const out = {};
  for (const t of arr || []) {
    const p = parseFloat(t.lastPrice), c = parseFloat(t.priceChangePercent);
    if (t.symbol && Number.isFinite(p)) out[t.symbol] = { fiyat: p, deg: Number.isFinite(c) ? c : null, t: Math.floor((t.closeTime || 0) / 1000) };
  }
  return out;
}
export function parseKlines(arr) {
  return (arr || []).map((k) => parseFloat(k?.[4])).filter(Number.isFinite);
}

// --- TEFAS (2026'daki yeni site: /api/funds/*, JSON gövdeli POST; yanıt { errorCode, errorMessage, resultList }) ---
// fonFiyatBilgiGetir: resultList[] { fonKodu, fonUnvan, tarih: "YYYY-MM-DD", fiyat, kategoriDerece, kategoriFonSay }
export function parseTefasPrices(j, kod = '') {
  const rows = Array.isArray(j?.resultList) ? j.resultList : [];
  const seen = new Map();
  let ad = '', derece = null, say = null;
  for (const r of rows) {
    const m = /^(\d{4})-(\d{2})-(\d{2})/.exec(String(r?.tarih || ''));
    const f = Number(r?.fiyat);
    if (!m || !Number.isFinite(f) || f <= 0) continue;
    if (kod && String(r.fonKodu || '').trim().toUpperCase() !== kod) continue;
    seen.set(Date.UTC(+m[1], +m[2] - 1, +m[3]), f);
    if (!ad && r.fonUnvan) ad = String(r.fonUnvan).trim();
    if (Number.isFinite(r.kategoriDerece)) derece = r.kategoriDerece;
    if (Number.isFinite(r.kategoriFonSay)) say = r.kategoriFonSay;
  }
  const seri = [...seen.entries()].sort((a, b) => a[0] - b[0]).map(([t, fiyat]) => ({ t, fiyat }));
  return { ad, seri, derece, say };
}

// fonGetiriBazliBilgiGetir: TEFAS'ta işlem gören bütün fonların dönem getirileri (tek çağrı)
export function parseTefasCatalog(j) {
  const rows = Array.isArray(j?.resultList) ? j.resultList : [];
  const n = (x) => (x === null || x === undefined || x === '' ? null : Number.isFinite(Number(x)) ? Number(x) : null);
  return rows
    .filter((r) => r && r.fonKodu && r.tefasDurum !== false)
    .map((r) => ({
      kod: String(r.fonKodu).trim().toUpperCase(),
      ad: String(r.fonUnvan || '').trim(),
      tur: String(r.fonTurAciklama || '').trim(),
      r1a: n(r.getiri1a),
      r3a: n(r.getiri3a),
      r6a: n(r.getiri6a),
      r1y: n(r.getiri1y),
      ryb: n(r.getiriyb),
      risk: n(r.riskDegeri),
    }));
}

// "Hisse Senedi Şemsiye Fonu" → "Hisse"
export function shortType(t) {
  const s = String(t || '').replace(/\s*Şemsiye Fonu\s*$/i, '').trim();
  const map = { 'Hisse Senedi': 'Hisse', 'Para Piyasası': 'Para piyasası', 'Kıymetli Madenler': 'Kıymetli maden', 'Borçlanma Araçları': 'Borçlanma' };
  return (map[s] || s).slice(0, 16);
}

// Yalnızca herkesin alabildiği fonlar sıralanır: serbest fonlar (nitelikli yatırımcıya) dışarıda.
// Veri hataları elenir: %1000 üstü getiri ya da herhangi bir dönemde -%90 (pay bölünmesi / fiyat
// sıfırlanması: TEFAS böyle fonlarda 1 yılı -%99,9, 1 ayı uçuk gösteriyor).
const glitch = (f) => [f.r1a, f.r3a, f.r6a, f.r1y].some((x) => Number.isFinite(x) && (x <= -90 || x >= 1000));
export function topFunds(list, key, n = 5) {
  return list
    .filter((f) => Number.isFinite(f[key]) && !glitch(f) && !/SERBEST/i.test(f.ad + ' ' + f.tur))
    .sort((a, b) => b[key] - a[key])
    .slice(0, n);
}

// Uzun fon adını ekrana sığacak biçime getirir.
const TR_LOWER = { I: 'ı', İ: 'i' };
function titleTr(w) {
  if (!w) return w;
  if (/^(VE|İLE)$/.test(w)) return w === 'VE' ? 've' : 'ile';
  if (/^\(?[A-Z0-9]{1,4}\)?$/.test(w) || /[&/]/.test(w)) return w; // kısaltmalar (TL, BIST, ABD, S&P)
  const low = w.replace(/[Iİ]/g, (c) => TR_LOWER[c]).toLocaleLowerCase('tr-TR');
  return low.charAt(0).toLocaleUpperCase('tr-TR') + low.slice(1);
}
export function shortFund(name) {
  // Uzun ayraç içleri atılır: "(HİSSE SENEDİ YOĞUN FON)"; kısa olanlar kalır: "(USD)", "(DÖVİZ)"
  let s = ' ' + String(name || '').toLocaleUpperCase('tr-TR').replace(/\([^)]{7,}\)/g, ' ').replace(/\s+/g, ' ') + ' ';
  const drop = [
    'PORTFÖY YÖNETİMİ A.Ş.', 'PORTFÖY YÖNETİMİ', 'PORTFÖY', 'A.Ş.', 'ŞEMSİYE', 'FONU', 'FON',
    'YATIRIM', 'BİRİNCİ', 'İKİNCİ', '(TL)', 'TL', 'TÜRK LİRASI',
  ];
  for (const d of drop) s = s.split(' ' + d + ' ').join(' ');
  s = s
    .replace(/ PARA PİYASASI /g, ' Para Piy. ')
    .replace(/ DEĞİŞKEN /g, ' Değişken ')
    .replace(/ HİSSE SENEDİ /g, ' Hisse ')
    .replace(/ KATILIM /g, ' Katılım ')
    .trim();
  const out = s.split(' ').map(titleTr).join(' ').replace(/\s+/g, ' ').trim();
  return out.length > 30 ? out.slice(0, 29).trimEnd() + '…' : out;
}

