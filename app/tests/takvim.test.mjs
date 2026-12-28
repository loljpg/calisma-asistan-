import test from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync, spawnSync } from 'node:child_process';
import { mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { manifestEkle } from '../native/kur.mjs';

const kok = path.join(import.meta.dirname, '..', 'native');
const javac = spawnSync('javac', ['-version']).status === 0;

test('kartın planları takvimle eşleşir (Esle.java)', { skip: javac ? false : 'javac yok' }, () => {
  const d = mkdtempSync(path.join(tmpdir(), 'esle-'));
  try {
    execFileSync('javac', ['-encoding', 'UTF-8', '-d', d, path.join(kok, 'java/com/loljpg/calismaasistani/Esle.java'), path.join(kok, 'test/EsleTest.java')], { stdio: 'pipe' });
    const o = execFileSync('java', ['-Dfile.encoding=UTF-8', '-cp', d, 'com.loljpg.calismaasistani.EsleTest'], { stdio: 'pipe' }).toString();
    assert.match(o, /^\d+ denetim/);
  } finally {
    rmSync(d, { recursive: true, force: true });
  }
});

test('manifest: izinler ve arka plan işi bir kez eklenir', () => {
  const xml = '<manifest>\n    <application>\n        <activity android:name=".MainActivity" />\n    </application>\n\n    <uses-permission android:name="android.permission.INTERNET" />\n</manifest>\n';
  const a = manifestEkle(xml);
  assert.equal(a.match(/EsitleIsi/g).length, 1);
  for (const i of ['READ_CALENDAR', 'WRITE_CALENDAR', 'RECEIVE_BOOT_COMPLETED', 'INTERNET']) assert.equal(a.split(`permission.${i}"`).length, 2);
  assert.ok(a.indexOf('EsitleIsi') < a.indexOf('</application>') && a.indexOf('READ_CALENDAR') > a.indexOf('</application>'));
  assert.equal(manifestEkle(a), a);
  assert.throws(() => manifestEkle('<manifest>'));
});
