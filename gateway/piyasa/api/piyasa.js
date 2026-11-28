// DAXEN VANE piyasa geçidi (Vercel, fra1). Döviz, altın, endeksler, kripto ve TEFAS fonlarını
// toplar, masa saatinin kolay okuduğu kısa satırlara çevirir (lib/piyasa.js, docs/piyasa.md).
// Anahtar, hesap ya da kişisel bilgi yoktur: yalnızca herkese açık fiyatlar okunur.
//   GET /api/piyasa?fon=HVT,TTE
import {
  render, parseFonParam, parseYahoo, parseBinanceTickers, parseKlines, parseTefasPrices, parseTefasCatalog,
  topFunds, shortFund, shortType, spark,
} from '../lib/piyasa.js';

const UA = 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0 Safari/537.36';
const ONS_GRAM = 31.1034768;

async function getJson(url, opt = {}) {
  const r = await fetch(url, {
    ...opt,
    headers: { 'User-Agent': UA, Accept: 'application/json', ...(opt.headers || {}) },
    signal: AbortSignal.timeout(opt.timeout || 7000),
  });
  const text = await r.text();
  if (!r.ok) throw new Error(`HTTP ${r.status}`);
  try {
    return JSON.parse(text);
  } catch {
    throw new Error('JSON değil');
  }
}

// Örnek (instance) belleği: taze süre içinde yeniden sorulmaz; kaynak hata verirse 24 saate kadar
// eski değer kullanılır (TEFAS birkaç istekten sonra 45 sn bekletiyor, Yahoo da arada 429 verebilir).
const memo = new Map();
async function cached(key, freshMs, fn) {
  const m = memo.get(key);
  if (m && Date.now() - m.at < freshMs) return m.v;
  try {
    const v = await fn();
    memo.set(key, { v, at: Date.now() });
    return v;
  } catch (e) {
    if (m && Date.now() - m.at < 24 * 3600e3) return m.v;
    throw e;
  }
}

// --- Yahoo (v8 chart: anahtarsız; son gün 15 dk aralıklı) ---
function yahoo(sym) {
  return cached('y:' + sym, 60e3, async () => {
    const q = `/v8/finance/chart/${encodeURIComponent(sym)}?range=1d&interval=15m&includePrePost=false`;
    try {
      return parseYahoo(await getJson('https://query1.finance.yahoo.com' + q));
    } catch {
      return parseYahoo(await getJson('https://query2.finance.yahoo.com' + q));
    }
  });
}

// --- Binance (yalnızca piyasa verisi sunucusu önce) ---
async function binance(path) {
  let err;
  for (const h of ['https://data-api.binance.vision', 'https://api.binance.com']) {
    try {
      return await getJson(h + path);
    } catch (e) {
      err = e;
    }
  }
  throw err;
}

// --- TEFAS ---
async function tefas(path, body) {
  const j = await getJson('https://www.tefas.gov.tr/api/funds/' + path, {
    method: 'POST',
    body: JSON.stringify(body),
    timeout: 12000,
    headers: { 'Content-Type': 'application/json' },
  });
  if (!Array.isArray(j?.resultList)) throw new Error(j?.errorMessage || 'boş yanıt');
  return j;
}
// Bütün fonların dönem getirileri günde bir değişir: 3 saat tutulur.
const catalog = () =>
  cached('tefas:getiri', 3 * 3600e3, async () =>
    parseTefasCatalog(
      await tefas('fonGetiriBazliBilgiGetir', {
        dil: 'TR', fonTipi: 'YAT', kurucuKodu: null, sfonTurKod: null, fonTurAciklama: null, islem: 1, fonTurKod: null, fonGrubu: null,
        donemGetiri1a: '1', donemGetiri3a: '1', donemGetiri6a: '1', donemGetiri1y: '1', donemGetiriyb: '1', donemGetiri3y: '1',
        donemGetiri5y: '1', basTarih: null, bitTarih: null, calismaTipi: 2, getiriOrani: '1',
      }),
    ),
  );
// Fon fiyatları akşam bir kez yayımlanır: 1 saat tutulur. periyod 1: son bir ay (~22 iş günü).
const prices = (kod) =>
  cached('tefas:fiyat:' + kod, 3600e3, async () => {
    const h = parseTefasPrices(await tefas('fonFiyatBilgiGetir', { fonKodu: kod, dil: 'TR', periyod: 1 }), kod);
    if (!h.seri.length) throw new Error('fon bulunamadı');
    return h;
  });

// --- Gruplar ---
const FX = [['USDTRY=X', 'USDTRY', 'Dolar'], ['EURTRY=X', 'EURTRY', 'Euro'], ['GBPTRY=X', 'GBPTRY', 'Sterlin'], ['EURUSD=X', 'EURUSD', 'Euro/Dolar']];
const IDX = [['XU100.IS', 'XU100', 'BIST 100'], ['XU030.IS', 'XU030', 'BIST 30'], ['^GSPC', 'SPX', 'S&P 500'], ['^IXIC', 'NDX', 'Nasdaq'], ['^GDAXI', 'DAX', 'DAX']];
const CRYPTO = [['BTCUSDT', 'BTC', 'Bitcoin'], ['ETHUSDT', 'ETH', 'Ethereum'], ['SOLUSDT', 'SOL', 'Solana']];

function yItem(kod, ad, y, birim, ex = {}) {
  const sp = spark(y.kapanislar);
  return {
    kod, ad, fiyat: y.fiyat, deg: y.onceki ? (y.fiyat / y.onceki - 1) * 100 : null, birim, sure: sp.s ? '1G' : '', egri: sp.s,
    ex: { ...ex, lo: sp.lo, hi: sp.hi, t: y.t, k: y.kapali ? 1 : '' },
  };
}

// Fonlar sırayla sorulur (TEFAS aynı anda gelen isteklerde daha çabuk bekletiyor).
async function sequential(list, fn) {
  const out = [];
  for (const x of list) out.push(await fn(x));
  return out;
}

async function build(fonlar) {
  const errors = [];
  const fail = (kaynak) => (e) => {
    errors.push({ kaynak, hata: e?.message || String(e) });
    return null;
  };

  const fxP = Promise.all(FX.map(([s]) => yahoo(s).catch(fail(s))));
  const idxP = Promise.all(IDX.map(([s]) => yahoo(s).catch(fail(s))));
  const onsP = yahoo('XAUUSD=X')
    .then((y) => ({ y, vadeli: false }))
    .catch(() => yahoo('GC=F').then((y) => ({ y, vadeli: true })))
    .catch(fail('altın'));
  const gumusP = yahoo('SI=F').catch(fail('gümüş'));
  const tickP = cached('bn:tick', 30e3, async () =>
    parseBinanceTickers(await binance('/api/v3/ticker/24hr?symbols=' + encodeURIComponent(JSON.stringify(CRYPTO.map((c) => c[0]))))),
  ).catch(fail('binance'));
  const klP = Promise.all(CRYPTO.map(([s]) => cached('bn:kl:' + s, 5 * 60e3, async () => parseKlines(await binance(`/api/v3/klines?symbol=${s}&interval=1h&limit=24`))).catch(() => [])));
  const tefasP = (async () => {
    const cat = await catalog().catch(fail('tefas getiri'));
    const hist = await sequential(fonlar, (k) => prices(k).catch(fail('tefas ' + k)));
    return { cat, hist };
  })();

  const [fx, idx, ons, gumus, tick, kl, { cat, hist }] = await Promise.all([fxP, idxP, onsP, gumusP, tickP, klP, tefasP]);
  const usd = fx[0];

  const doviz = { id: 'doviz', ad: 'Döviz', items: [] };
  FX.forEach(([, kod, ad], i) => fx[i] && doviz.items.push(yItem(kod, ad, fx[i], kod === 'EURUSD' ? '$' : 'TL')));

  // Gram altın = ons (USD) × dolar kuru / 31,1035 (has altın; kuyumcu fiyatı işçilik ve makasla farklıdır)
  const altin = { id: 'altin', ad: 'Altın', items: [] };
  if (ons?.y && usd) {
    const g = (ons.y.fiyat * usd.fiyat) / ONS_GRAM;
    const gPrev = ons.y.onceki && usd.onceki ? (ons.y.onceki * usd.onceki) / ONS_GRAM : null;
    const sp = spark(ons.y.kapanislar.map((x) => (x * usd.fiyat) / ONS_GRAM));
    altin.items.push({
      kod: 'GRAM', ad: 'Gram altın', fiyat: g, deg: gPrev ? (g / gPrev - 1) * 100 : null, birim: 'TL', sure: sp.s ? '1G' : '', egri: sp.s,
      ex: { lo: sp.lo, hi: sp.hi, t: ons.y.t, h: 1 },
    });
  }
  // v=1: vadeli işlem fiyatı (COMEX); masa saati bilgi satırında belirtir
  if (ons?.y) altin.items.push(yItem('ONS', 'Ons altın', ons.y, '$', ons.vadeli ? { v: 1 } : {}));
  if (gumus) altin.items.push(yItem('GUMUS', 'Gümüş (ons)', gumus, '$', { v: 1 }));

  const borsa = { id: 'borsa', ad: 'Borsa', items: [] };
  IDX.forEach(([, kod, ad], i) => idx[i] && borsa.items.push(yItem(kod, ad, idx[i], '', kod.startsWith('XU') ? { gec: 15 } : {})));

  const kripto = { id: 'kripto', ad: 'Kripto', items: [] };
  CRYPTO.forEach(([s, kod, ad], i) => {
    const t = tick?.[s];
    if (!t) return;
    const sp = spark(kl[i]);
    kripto.items.push({
      kod, ad, fiyat: t.fiyat, deg: t.deg, birim: '$', sure: sp.s ? '1G' : '', egri: sp.s,
      ex: { lo: sp.lo, hi: sp.hi, t: t.t, tl: usd ? Math.round(t.fiyat * usd.fiyat) : '' },
    });
  });

  const byKod = new Map((cat || []).map((f) => [f.kod, f]));
  const fonum = { id: 'fonum', ad: 'Fonlarım', items: [] };
  fonlar.forEach((kod, i) => {
    const h = hist[i], r = byKod.get(kod);
    const seri = h?.seri || [];
    if (!seri.length && !r) return;
    const son = seri[seri.length - 1], once = seri[seri.length - 2];
    const sp = spark(seri.map((p) => p.fiyat));
    const r1a = r?.r1a ?? (seri.length > 1 ? (son.fiyat / seri[0].fiyat - 1) * 100 : null);
    fonum.items.push({
      kod, ad: shortFund(h?.ad || r?.ad || kod), fiyat: son?.fiyat ?? null, deg: son && once ? (son.fiyat / once.fiyat - 1) * 100 : null,
      birim: 'TL', sure: sp.s ? '1A' : '', egri: sp.s,
      ex: {
        lo: sp.lo, hi: sp.hi, t: son ? Math.floor(son.t / 1000) : '', '1A': r1a?.toFixed(2), '1Y': r?.r1y?.toFixed(2), YB: r?.ryb?.toFixed(2),
        tur: r ? shortType(r.tur) : '', r: r?.risk ?? '', sira: h?.derece && h?.say ? `${h.derece}/${h.say}` : '',
      },
    });
  });

  const top = (id, ad, key, g) => ({
    id, ad,
    items: topFunds(cat || [], key).map((f) => ({
      kod: f.kod, ad: shortFund(f.ad), fiyat: null, deg: f[key], birim: '', sure: '', egri: '',
      ex: { g, '1A': f.r1a?.toFixed(2), '1Y': f.r1y?.toFixed(2), tur: shortType(f.tur), r: f.risk ?? '' },
    })),
  });

  return {
    groups: [doviz, altin, borsa, kripto, fonum, top('enfon1a', 'Son 1 ayın en iyileri', 'r1a', '1A'), top('enfon1y', 'Son 1 yılın en iyileri', 'r1y', '1Y')],
    errors,
  };
}

export async function GET(request) {
  const u = new URL(request.url);
  const fonlar = parseFonParam(u.searchParams.get('fon') ?? 'HVT');
  const { groups, errors } = await build(fonlar);
  const ok = groups.some((g) => g.items.length);
  return new Response(render(groups, errors), {
    status: ok ? 200 : 502,
    headers: {
      'Content-Type': 'text/plain; charset=utf-8',
      'Access-Control-Allow-Origin': '*',
      'Cache-Control': ok ? 'public, s-maxage=120, stale-while-revalidate=600' : 'no-store',
    },
  });
}
