// `npx cap add android`dan sonra çalışır: takvim eklentisini (native/java) projeye kopyalar, izinleri ve arka plan
// işini AndroidManifest.xml'e yazar. Kullanım: node native/kur.mjs [android klasörü]
import { cpSync, readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import path from 'node:path';

const kok = path.dirname(fileURLToPath(import.meta.url));

export function manifestEkle(xml) {
  const izin = ['READ_CALENDAR', 'WRITE_CALENDAR', 'RECEIVE_BOOT_COMPLETED']
    .filter((i) => !xml.includes(`android.permission.${i}`))
    .map((i) => `    <uses-permission android:name="android.permission.${i}" />\n`)
    .join('');
  const is = xml.includes('.EsitleIsi') ? '' : `        <service
            android:name=".EsitleIsi"
            android:exported="false"
            android:permission="android.permission.BIND_JOB_SERVICE" />\n`;
  if (!/<\/application>/.test(xml) || !/<\/manifest>/.test(xml)) throw new Error('AndroidManifest.xml beklenen biçimde değil');
  return xml.replace(/[ \t]*<\/application>/, (m) => is + m).replace(/[ \t]*<\/manifest>/, (m) => izin + m);
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const android = path.resolve(process.argv[2] || path.join(kok, '..', 'android'));
  const ana = path.join(android, 'app', 'src', 'main');
  cpSync(path.join(kok, 'java'), path.join(ana, 'java'), { recursive: true });
  const m = path.join(ana, 'AndroidManifest.xml');
  writeFileSync(m, manifestEkle(readFileSync(m, 'utf8')));
  console.log(readFileSync(m, 'utf8'));
}
