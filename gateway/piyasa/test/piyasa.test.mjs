import { test } from 'node:test';
import assert from 'node:assert/strict';
import {
  spark, num, pct, line, render, parseFonParam, parseYahoo, parseBinanceTickers, parseKlines, parseTefasPrices,
  parseTefasCatalog, topFunds, shortFund, shortType, SPARK_ABC,
} from '../lib/piyasa.js';

test('eğri 0..63 arasında ölçeklenir, uçlar korunur', () => {
  const r = spark([10, 20, 30]);
  assert.equal(r.s, '0' + SPARK_ABC[32] + '_');
  assert.equal(r.lo, 10);
  assert.equal(r.hi, 30);
  assert.equal(spark([5]).s, '');
  assert.equal(spark([7, 7, 7]).s, SPARK_ABC[32].repeat(3));
  const long = Array.from({ length: 96 }, (_, i) => i);
  const l = spark(long);
  assert.equal(l.s.length, 32);
  assert.equal(l.hi, 95); // son nokta son değer
  assert.equal(spark([1, NaN, null, 3]).s.length, 2);
});

test('sayı biçimi', () => {
  assert.equal(num(42.51234), '42.512');
  assert.equal(num(4321.567), '4321.57');
  assert.equal(num(1.2345678), '1.2346');
  assert.equal(num(0.0123456), '0.012346');
  assert.equal(num(null), '');
  assert.equal(pct(-0.126), '-0.13');
});

test('satır ve çıktı biçimi', () => {
  const l = line({ kod: 'USDTRY', ad: 'Do\tlar', fiyat: 42.5, deg: 0.1, birim: 'TL', sure: '1G', egri: '0_', ex: { lo: 42.123456, hi: 43, k: '', t: 5 } });
  assert.equal(l, 'I\tUSDTRY\tDo lar\t42.500\t0.10\tTL\t1G\t0_\tlo=42.123;hi=43;t=5');
  const out = render([{ id: 'a', ad: 'A', items: [] }, { id: 'b', ad: 'B', items: [{ kod: 'X', ad: 'x' }] }], [{ kaynak: 'k', hata: 'h\nh' }], 1000e3);
  assert.equal(out, 'DXP\t1\t1000\nG\tb\tB\nI\tX\tx\t\t\t\t\t\t\nE\tk\th h\n');
});

test('fon listesi süzülür', () => {
  assert.deepEqual(parseFonParam('hvt, TTE;x,hvt,ABCDEF'), ['HVT', 'TTE']);
  assert.deepEqual(parseFonParam(''), []);
  assert.equal(parseFonParam('A1,A2,A3,A4,A5,A6,A7,A8,A9').length, 6);
});

test('Yahoo yanıtı', () => {
  const j = {
    chart: {
      result: [{
        meta: { regularMarketPrice: 42.5, chartPreviousClose: 42.0, regularMarketTime: 100, currentTradingPeriod: { regular: { start: 50, end: 150 } } },
        indicators: { quote: [{ close: [41.9, null, 42.5] }] },
      }],
    },
  };
  const y = parseYahoo(j, 120);
  assert.equal(y.fiyat, 42.5);
  assert.equal(y.onceki, 42.0);
  assert.deepEqual(y.kapanislar, [41.9, 42.5]);
  assert.equal(y.kapali, false);
  assert.equal(parseYahoo(j, 200).kapali, true);
  assert.throws(() => parseYahoo({ chart: { result: null, error: { description: 'No data' } } }), /No data/);
});

test('Binance yanıtları', () => {
  const t = parseBinanceTickers([{ symbol: 'BTCUSDT', lastPrice: '91000.5', priceChangePercent: '-1.25', closeTime: 1700000000000 }]);
  assert.deepEqual(t.BTCUSDT, { fiyat: 91000.5, deg: -1.25, t: 1700000000 });
  assert.deepEqual(parseKlines([[0, '1', '2', '0', '1.5'], [0, '1', '2', '0', 'x']]), [1.5]);
});

test('TEFAS fiyatları tarihe göre sıralanır, tekrarlar ve sıfırlar atılır', () => {
  const h = parseTefasPrices({ errorCode: null, resultList: [
    { fonKodu: 'HVT', fonUnvan: 'ALLBATROSS', tarih: '2026-11-27', fiyat: 5.2313, kategoriDerece: 1, kategoriFonSay: 86 },
    { fonKodu: 'HVT', fonUnvan: 'ALLBATROSS', tarih: '2026-11-26', fiyat: 5.2270 },
    { fonKodu: 'HVT', tarih: '2026-11-26', fiyat: 5.2270 },
    { fonKodu: 'HVT', tarih: '2026-11-28', fiyat: 0 },
    { fonKodu: 'HVT', tarih: 'bozuk', fiyat: 1 },
  ] });
  assert.equal(h.ad, 'ALLBATROSS');
  assert.deepEqual(h.seri.map((p) => p.fiyat), [5.227, 5.2313]);
  assert.equal(h.seri[1].t, Date.UTC(2026, 10, 27));
  assert.equal(h.derece, 1);
  assert.equal(h.say, 86);
  assert.deepEqual(parseTefasPrices({ resultList: null }).seri, []);
});

test('TEFAS getirileri ve en iyiler (serbest fonlar dışarıda)', () => {
  const r = parseTefasCatalog({ resultList: [
    { fonKodu: 'aaa', fonUnvan: 'A HİSSE', fonTurAciklama: 'Hisse Senedi Şemsiye Fonu', tefasDurum: true, getiri1a: 5, getiri1y: 80, riskDegeri: '6' },
    { fonKodu: 'BBB', fonUnvan: 'B FON', fonTurAciklama: 'Serbest Şemsiye Fonu', tefasDurum: true, getiri1a: 50, getiri1y: 300 },
    { fonKodu: 'CCC', fonUnvan: 'C', tefasDurum: true, getiri1a: '7.5', getiri1y: null },
    { fonKodu: 'DDD', fonUnvan: 'D', tefasDurum: true, getiri1a: 5000 },
    { fonKodu: 'EEE', fonUnvan: 'E', tefasDurum: false, getiri1a: 90 },
  ] });
  assert.equal(r.length, 4);
  assert.equal(r[0].kod, 'AAA');
  assert.equal(r[0].risk, 6);
  assert.equal(r[2].r1a, 7.5);
  assert.equal(r[2].r1y, null);
  assert.deepEqual(topFunds(r, 'r1a').map((f) => f.kod), ['CCC', 'AAA']);
  assert.deepEqual(topFunds(r, 'r1y').map((f) => f.kod), ['AAA']);
  assert.equal(shortType('Hisse Senedi Şemsiye Fonu'), 'Hisse');
  assert.equal(shortType('Değişken Şemsiye Fonu'), 'Değişken');
});

test('fon adı kısaltılır', () => {
  assert.equal(shortFund('ALLBATROSS PORTFÖY BİRİNCİ PARA PİYASASI (TL) FONU'), 'Allbatross Para Piy.');
  assert.equal(shortFund('İŞ PORTFÖY BIST TEKNOLOJİ FONU'), 'İş BIST Teknoloji');
  assert.ok(shortFund('X'.repeat(80)).length <= 30);
});


test('başka fonun satırları alınmaz', () => {
  const h = parseTefasPrices({ resultList: [{ fonKodu: 'AAA', tarih: '2026-11-27', fiyat: 2 }, { fonKodu: 'HVT', tarih: '2026-11-27', fiyat: 5 }] }, 'HVT');
  assert.deepEqual(h.seri.map((p) => p.fiyat), [5]);
});

test('veri hatalı fonlar ve ayraçlar', () => {
  const list = [
    { kod: 'KHA', ad: 'K', tur: 'Hisse', r1a: 41.5, r1y: -99.91 },
    { kod: 'OK1', ad: 'O', tur: 'Hisse', r1a: 9, r1y: 30 },
  ];
  assert.deepEqual(topFunds(list, 'r1a').map((f) => f.kod), ['OK1']);
  assert.equal(shortFund('PARDUS PORTFÖY HİSSE SENEDİ (HİSSE SENEDİ YOĞUN FON)'), 'Pardus Hisse');
  assert.equal(shortFund('ZİRAAT PORTFÖY S&P/OIC COMCEC FONU'), 'Ziraat S&P/OIC Comcec');
  assert.equal(shortFund('GARANTİ PORTFÖY TURİZM VE SEYAHAT DEĞİŞKEN FON'), 'Garanti Turizm ve Seyahat Değ…');
  assert.equal(shortFund('İŞ PORTFÖY EUROBOND (USD) FONU'), 'İş Eurobond (USD)');
});
