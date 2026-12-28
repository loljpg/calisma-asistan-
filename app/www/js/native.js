// Telefonun yerel özellikleri: bildirimler, sistem çubukları, güncelleme kontrolü.
// Tarayıcıda (önizleme) bu özellikler sessizce devre dışı kalır.
import { BUILD } from './version.js';

export { BUILD };
export const REPO = 'loljpg/calisma-asistan-';

const capExports = () => window.capacitorExports;
export const isNative = () => !!window.Capacitor?.isNativePlatform?.();

let notifPlugin = null;
function notifications() {
  if (notifPlugin) return notifPlugin;
  const register = capExports()?.registerPlugin;
  if (!register || !isNative()) return null;
  notifPlugin = register('LocalNotifications');
  return notifPlugin;
}

let appPlugin = null;
function app() {
  if (appPlugin) return appPlugin;
  const register = capExports()?.registerPlugin;
  if (!register || !isNative()) return null;
  appPlugin = register('App');
  return appPlugin;
}

// Android geri tuşu. handler false döndürürse uygulama kapanır.
export function onBackButton(handler) {
  const p = app();
  if (!p) return;
  p.addListener('backButton', () => {
    if (handler() === false) p.exitApp();
  });
}

// Uygulama öne geldiğinde handler(true), arka plana geçtiğinde handler(false).
export function onAppState(handler) {
  const p = app();
  if (p) {
    p.addListener('appStateChange', ({ isActive }) => handler(!!isActive));
  } else {
    document.addEventListener('visibilitychange', () => handler(document.visibilityState === 'visible'));
  }
}

// Takvim ve paylaşma eklentisi (native/java). Tarayıcıda ve eski kurulumda yok.
let daxenPlugin = null;
function daxen() {
  if (daxenPlugin) return daxenPlugin;
  const register = capExports()?.registerPlugin;
  if (!register || !isNative() || !window.Capacitor?.isPluginAvailable?.('Daxen')) return null;
  daxenPlugin = register('Daxen');
  return daxenPlugin;
}
const oturum = (c) => ({ dbUrl: c?.dbUrl || '', apiKey: c?.apiKey || '', refreshToken: c?.refreshToken || '', uid: c?.uid || '' });

export const takvimVar = () => !!daxen();
export const takvimDurum = async () => daxen()?.durum() ?? null;
export const takvimAc = async (cloud) => daxen()?.ac(oturum(cloud)) ?? null;
export const takvimKapat = async () => daxen()?.kapat() ?? null;
// Paylaşım açıksa bir tur yapar: karttaki planlar takvime, takvimin 7 günü karta. Kapalıysa bir şey yapmaz.
export const takvimEsitle = async (cloud) => daxen()?.esitle(oturum(cloud)) ?? null;

// Düz metni telefonun paylaşma penceresiyle verir; olmazsa panoya bırakılması için false döner.
export async function metinPaylas(baslik, metin) {
  const p = daxen();
  if (!p) return false;
  await p.paylas({ baslik, metin });
  return true;
}

// dark: koyu arka plan, yani durum çubuğunda açık renkli simgeler.
export async function setSystemBars(dark) {
  try {
    const { SystemBars, SystemBarsStyle } = capExports() || {};
    if (isNative() && SystemBars && SystemBarsStyle) await SystemBars.setStyle({ style: dark ? SystemBarsStyle.Dark : SystemBarsStyle.Light });
  } catch {
    /* önemli değil */
  }
}

export async function ensureNotifPermission() {
  const p = notifications();
  if (!p) return false;
  try {
    let r = await p.checkPermissions();
    if (r.display !== 'granted') r = await p.requestPermissions();
    return r.display === 'granted';
  } catch {
    return false;
  }
}

// Eski bildirimleri iptal edip yenilerini kurar; kurulan kimlikleri döndürür.
export async function scheduleNotifications(list, oldIds = []) {
  const p = notifications();
  if (!p) return [];
  try {
    if (oldIds.length) await p.cancel({ notifications: oldIds.map((id) => ({ id })) });
    if (!list.length) return [];
    if (!(await ensureNotifPermission())) return [];
    await p.schedule({
      notifications: list.map((n) => ({
        id: n.id,
        title: n.title,
        body: n.body,
        schedule: { at: n.at, allowWhileIdle: true }
      }))
    });
    return list.map((n) => n.id);
  } catch (e) {
    console.warn('Bildirim kurulamadı', e);
    return [];
  }
}

export async function checkUpdate() {
  const res = await fetch(`https://api.github.com/repos/${REPO}/releases/latest`, {
    headers: { accept: 'application/vnd.github+json' }
  });
  if (!res.ok) throw new Error('Güncelleme bilgisi alınamadı.');
  const r = await res.json();
  const latest = parseInt(String(r.tag_name || '').replace(/^v/, ''), 10);
  const asset = (r.assets || []).find((a) => a.name.endsWith('.apk'));
  return {
    latest,
    current: BUILD,
    newer: Number.isFinite(latest) && BUILD > 0 && latest > BUILD,
    url: asset?.browser_download_url || r.html_url
  };
}
