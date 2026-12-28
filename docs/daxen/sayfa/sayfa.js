(() => {
const $ = i => document.getElementById(i), ISIK = [[36, 96, 216], [106, 184, 255], [230, 246, 255]], KIS = [1, .82, .62];
const yukle = u => new Promise((ok, no) => { const i = new Image(); i.onload = () => ok(i); i.onerror = no; i.src = u; });
const ayir = (img, w, h) => KIS.map(k => { const c = document.createElement("canvas"); c.width = img.naturalWidth || img.width; c.height = h; const g = c.getContext("2d", { willReadFrequently: true }); g.drawImage(img, 0, 0); if (k < 1) { const d = g.getImageData(0, 0, c.width, h), p = d.data; for (let i = 0; i < p.length; i += 4) for (const r of ISIK) if (p[i] === r[0] && p[i + 1] === r[1] && p[i + 2] === r[2]) { p[i] *= k * k; p[i + 1] *= k; p[i + 2] *= .5 + k / 2; break; } g.putImageData(d, 0, 0); } return c; });
const DONGU = [[0, 4], [1, 2], [2, 4], [1, 2], [0, 4], [1, 2], [2, 4], [1, 2], [0, 2], [3, 1], [4, 9], [3, 1], [0, 4], [1, 2], [2, 4], [1, 2]], KOL = [[5, 1], [6, 1], [7, 11], [6, 1], [5, 1], [0, 3]];
let sira = [...DONGU], kare = 0, kalan = 4, n = 0, V; const g2 = $("sahne").getContext("2d"), ciz = () => { if (!V) return; g2.clearRect(0, 0, 270, 246); g2.drawImage(V[[0, 0, 0, 1, 2, 2, 1, 0][(n >> 1) % 8]], kare * 270, 0, 270, 246, 0, 0, 270, 246); };
const dokun = () => { sira = [...KOL]; [kare, kalan] = sira.shift(); ciz(); }; $("sahne").onclick = dokun; $("sahne").onkeydown = e => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); dokun(); } };
$("yan").src = CIZIM.v1; $("kafa").src = CIZIM.h1; const renk = i => { $("ay").src = CIZIM["ay" + i]; [...$("renkler").children].forEach((b, j) => b.setAttribute("aria-pressed", String(i === j))); }; [...$("renkler").children].forEach((b, i) => { b.onclick = () => renk(i); }); renk(1);
yukle(CIZIM.b1).then(im => { V = ayir(im, 270, 246); ciz(); if (matchMedia("(prefers-reduced-motion: reduce)").matches) return; setInterval(() => { n++; if (--kalan <= 0) { if (!sira.length) sira = [...DONGU]; [kare, kalan] = sira.shift(); } ciz(); }, 125); }).catch(() => {});
// sohbet: her söz o an üretilir
const iki = n => String(n).padStart(2, "0"), GUN = ["Pazar", "Pazartesi", "Salı", "Çarşamba", "Perşembe", "Cuma", "Cumartesi"];
const A = window.ATOLYE, gelecek = () => { const d = new Date(); return A.K.plan.filter(p => new Date(p.at.replace(" ", "T")) > d).sort((x, y) => x.at < y.at ? -1 : 1); };
const saat = () => { const d = new Date(); return `KART: şu an ${d.getFullYear()}-${iki(d.getMonth() + 1)}-${iki(d.getDate())} ${A.meşgul() ? "22:00" : iki(d.getHours()) + ":" + iki(d.getMinutes())}, ${GUN[d.getDay()]}. Planlar: ${gelecek().map((p, i) => `${i + 1}) ${p.at} ${p.ad}`).join("; ") || "yok"}.`; };
let gecmis = [], kes;
const satir = (t, s) => { const d = document.createElement("div"); d.className = s; d.textContent = t; $("konus").append(d); $("konus").scrollTop = 1e6; return d; };
const temiz = (h, bitti) => { let s = h.replace(/\r/g, ""); const m = s.match(/^\s*ruh\s*:[^\n]*\n/i); if (m) s = s.slice(m[0].length); else if (!bitti) return { soz: "", emir: [] }; const emir = []; const L = s.split("\n").filter((l, i, a) => { const x = l.trim(); if (/^(PLAN|S[Iİ]L)\|/.test(x)) { emir.push(x); return false; } return bitti || i < a.length - 1 || !/^(P|PL|PLA|PLAN|S|S[Iİ]|S[Iİ]L)$/.test(x); }); return { soz: L.join("\n").replace(/[*#`]/g, "").trim(), emir }; };
const soyle = async (sample, m) => {
  kes?.abort(); const k = kes = new AbortController(); satir(m, "sen"); const d = satir("…", "o"); $("durum").textContent = ""; A.dusun();
  let g = [...gecmis, { role: "user", content: m }].slice(-15); while (g[0].role !== "user") g.shift();
  g = g.map((v, i) => ({ role: v.role, content: (i ? "" : KISILIK.replaceAll("{AD}", "Usta") + "\n\n---\n") + (i === g.length - 1 ? saat() + "\n" : "") + v.content }));
  try {
    const r = await sample(g, { cache: false, signal: k.signal, onText: ({ text }) => { if (k.signal.aborted || /^Thinking/.test(text)) return; const a = temiz(text, false); if (a.soz) { d.textContent = a.soz; A.soyle(a.soz, false); } $("konus").scrollTop = 1e6; } });
    if (k.signal.aborted) return; const a = temiz(r.text, true); d.textContent = a.soz; A.soyle(a.soz, true); gecmis.push({ role: "user", content: m }, { role: "assistant", content: r.text }); gecmis = gecmis.slice(-20);
    if (a.emir.length) { const L = gelecek(), sil = []; for (const e of a.emir) { const [q, x, y] = e.split("|").map(v => v.trim()); if (q === "PLAN") { if (/^\d{4}-\d\d-\d\d \d\d:\d\d$/.test(x) && y && !isNaN(new Date(x.replace(" ", "T")))) L.push({ at: x, ad: y.slice(0, 60) }); } else sil.push(+x - 1); } A.K.plan = L.filter((_, i) => !sil.includes(i)); A.sakla(); }
  } catch (e) { if (k.signal.aborted) { d.remove(); return; } d.remove(); A.soyle("", true); $("durum").textContent = e?.code === "not_granted" ? "Konuşma izni verilmedi, sessiz kalıyor." : e?.code === "rate_limited" ? "Çok sık soruldu, biraz sonra yaz." : "Cevap üretilemedi. Yeniden yaz."; }
};
window.claude?.use?.("sample").then(s => { if (!s) return; $("form").hidden = false; $("yaz").onfocus = () => A.dinle(); $("yaz").onblur = () => A.birak(); $("form").onsubmit = e => { e.preventDefault(); const m = $("yaz").value.trim(); if (!m) return; $("yaz").value = ""; $("sohbet").hidden = false; soyle(s, m); }; }).catch(() => {});
})();
