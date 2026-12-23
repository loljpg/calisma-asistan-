package tr.daxen.muzik;

import android.content.ContentUris;
import android.content.Context;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.provider.MediaStore;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.IOException;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;

/** Karttan gelen aramalar: şarkı (iTunes araması, olmazsa LRCLIB), internet radyosu (Radio Browser), telefondaki müzik */
final class Finder {
    private static final int MAX = 18;
    private static final String[] RB = {"de1", "de2", "fi1", "at1", "nl1", "all"};

    private final Context ctx;
    private final SharedPreferences prefs;
    private int rb;

    static final class Song {
        long id, bucket;
        String title, artist, folder, key;
        long dur;

        Item item() {
            return new Item(Wire.LOCAL, title, artist.isEmpty() ? "Telefonda" : artist, Long.toString(id), false);
        }

        Uri uri() {
            return ContentUris.withAppendedId(MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, id);
        }
    }

    private List<Song> songs;
    private long songsAt;

    Finder(Context ctx, SharedPreferences prefs) {
        this.ctx = ctx;
        this.prefs = prefs;
    }

    // ---------------------------------------------------------------- şarkı
    List<Item> songs(String q, String appName) throws IOException {
        List<Item> r = new ArrayList<>();
        r.add(new Item(Wire.SONG, "“" + q + "”", appName + " ne bulursa çalsın", q, false));
        for (Song s : local(q)) {
            if (r.size() == 4) break;
            r.add(s.item());
        }
        Set<String> seen = new HashSet<>();
        IOException err = null;
        try {
            itunes(q, r, seen);
        } catch (IOException | JSONException e) {
            err = new IOException(e.getMessage());
        }
        if (seen.isEmpty()) try {
            lrclib(q, r, seen);
            err = null;
        } catch (IOException | JSONException e) {
            if (err == null) err = new IOException(e.getMessage());
        }
        if (err != null && r.size() == 1) throw err;
        r.add(new Item(Wire.SONG, "“" + q + "” listesi", "Bu adda bir çalma listesi", q, true));
        return r;
    }

    private static void add(String title, String artist, String album, List<Item> r, Set<String> seen) {
        if (title.isEmpty() || r.size() >= MAX || !seen.add(Names.fold(Names.clean(title)) + "/" + Names.fold(artist))) return;
        r.add(new Item(Wire.SONG, title, album.isEmpty() || album.equals(title) ? artist : artist + " · " + album, artist + " " + Names.clean(title), false));
    }

    private void itunes(String q, List<Item> r, Set<String> seen) throws IOException, JSONException {
        JSONArray a = new JSONObject(Net.text("https://itunes.apple.com/search?country=tr&media=music&entity=song&limit=25&term=" + Net.enc(q))).getJSONArray("results");
        for (int i = 0; i < a.length(); i++) {
            JSONObject o = a.getJSONObject(i);
            add(o.optString("trackName"), o.optString("artistName"), o.optString("collectionName").replaceAll(" - (Single|EP)$", ""), r, seen);
        }
    }

    private void lrclib(String q, List<Item> r, Set<String> seen) throws IOException, JSONException {
        JSONArray a = new JSONArray(Net.text("https://lrclib.net/api/search?q=" + Net.enc(q)));
        for (int i = 0; i < a.length(); i++) {
            JSONObject o = a.getJSONObject(i);
            add(o.optString("trackName"), o.optString("artistName"), o.isNull("albumName") ? "" : o.optString("albumName"), r, seen);
        }
    }

    // ---------------------------------------------------------------- radyo
    /** q boş: son dinlenenler ve lofi yayınları */
    List<Item> radio(String q) throws IOException {
        List<Item> r = new ArrayList<>();
        Set<String> seen = new HashSet<>();
        if (q.isEmpty())
            for (Item i : recent())
                if (seen.add(i.ref)) r.add(i);
        IOException err = null;
        String common = "&codec=MP3&hidebroken=true&order=votes&reverse=true&limit=24";
        String[] ask = q.isEmpty() ? new String[]{"tag=lofi"} : new String[]{"name=" + Net.enc(q), "tag=" + Net.enc(q.toLowerCase(java.util.Locale.ROOT))};
        for (String s : ask) {
            if (r.size() >= MAX) break;
            try {
                JSONArray a = new JSONArray(browser("/json/stations/search?" + s + common));
                for (int i = 0; i < a.length() && r.size() < MAX; i++) {
                    JSONObject o = a.getJSONObject(i);
                    String url = o.optString("url_resolved"), name = o.optString("name").replaceAll("\\s+", " ").trim();
                    if (url.isEmpty()) url = o.optString("url");
                    if (name.isEmpty() || !url.startsWith("http") || o.optInt("bitrate") > 320 || !seen.add(url)) continue;
                    String tags = o.optString("tags").replace(",", ", ");
                    int br = o.optInt("bitrate");
                    r.add(new Item(Wire.RADIO, name, (br > 0 ? br + " kbps" : "radyo") + (tags.isEmpty() ? "" : " · " + tags), url, false));
                }
            } catch (IOException | JSONException e) {
                err = new IOException(e.getMessage());
            }
        }
        if (r.isEmpty() && err != null) throw err;
        return r;
    }

    private String browser(String path) throws IOException {
        IOException err = null;
        for (int i = 0; i < RB.length; i++) {
            try {
                return Net.text("https://" + RB[rb] + ".api.radio-browser.info" + path);
            } catch (IOException e) {
                err = e;
                rb = (rb + 1) % RB.length;
            }
        }
        throw err;
    }

    List<Item> recent() {
        List<Item> r = new ArrayList<>();
        for (String s : prefs.getString("radyolar", "").split("\n")) {
            Item i = s.isEmpty() ? null : Item.load(s);
            if (i != null) r.add(i);
        }
        return r;
    }

    void played(Item radio) {
        StringBuilder b = new StringBuilder(radio.save());
        int n = 1;
        for (Item i : recent())
            if (!i.ref.equals(radio.ref) && n++ < 6) b.append('\n').append(i.save());
        prefs.edit().putString("radyolar", b.toString()).apply();
    }

    // ---------------------------------------------------------------- telefondaki müzik
    static boolean allowed(Context c) {
        String p = Build.VERSION.SDK_INT >= 33 ? "android.permission.READ_MEDIA_AUDIO" : "android.permission.READ_EXTERNAL_STORAGE";
        return c.checkSelfPermission(p) == PackageManager.PERMISSION_GRANTED;
    }

    synchronized List<Song> all() {
        long now = android.os.SystemClock.elapsedRealtime();
        if (songs != null && now - songsAt < 120000) return songs;
        List<Song> r = new ArrayList<>();
        if (!allowed(ctx)) return r;
        String[] cols = {"_id", "title", "artist", "duration", "bucket_id", "bucket_display_name"};
        try (Cursor c = ctx.getContentResolver().query(MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, cols, "is_music != 0 AND duration > 30000", null, "date_added DESC")) {
            while (c != null && c.moveToNext() && r.size() < 6000) {
                Song s = new Song();
                s.id = c.getLong(0);
                s.title = c.isNull(1) ? "Adsız" : c.getString(1);
                s.artist = c.isNull(2) || c.getString(2).equals("<unknown>") ? "" : c.getString(2);
                s.dur = c.getLong(3);
                s.bucket = c.getLong(4);
                s.folder = c.isNull(5) ? "" : c.getString(5);
                s.key = Names.fold(s.title + s.artist + s.folder);
                r.add(s);
            }
        } catch (RuntimeException e) {
            return r;
        }
        songs = r;
        songsAt = now;
        return r;
    }

    /** Bütün sözcükleri geçen şarkılar */
    List<Song> local(String q) {
        List<Song> r = new ArrayList<>();
        List<String> w = new ArrayList<>();
        for (String s : q.trim().split("\\s+")) if (!Names.fold(s).isEmpty()) w.add(Names.fold(s));
        if (w.isEmpty()) return r;
        for (Song s : all()) {
            boolean ok = true;
            for (String k : w) ok &= s.key.contains(k);
            if (ok) r.add(s);
        }
        return r;
    }

    /** q boş: klasörler, sonra son eklenenler */
    List<Item> phone(String q) {
        List<Item> r = new ArrayList<>();
        if (!q.isEmpty()) {
            for (Song s : local(q)) if (r.size() < MAX) r.add(s.item());
            return r;
        }
        Map<Long, int[]> n = new LinkedHashMap<>();
        Map<Long, String> name = new LinkedHashMap<>();
        for (Song s : all()) {
            n.computeIfAbsent(s.bucket, k -> new int[1])[0]++;
            name.put(s.bucket, s.folder);
        }
        for (Map.Entry<Long, int[]> e : n.entrySet())
            if (e.getValue()[0] > 1 && r.size() < 8)
                r.add(new Item(Wire.LOCAL, name.get(e.getKey()), "Klasör: " + e.getValue()[0] + " şarkı, karışık", "klasor:" + e.getKey(), false));
        for (Song s : all()) if (r.size() < MAX) r.add(s.item());
        return r;
    }

    /** Seçilen satırdan başlayan sıra */
    List<Song> queue(Item it, List<Item> around) {
        List<Song> r = new ArrayList<>(), all = all();
        if (it.ref.startsWith("klasor:")) {
            long b = Long.parseLong(it.ref.substring(7));
            for (Song s : all) if (s.bucket == b) r.add(s);
            Collections.shuffle(r);
            return r;
        }
        Map<String, Song> by = new java.util.HashMap<>();
        for (Song s : all) by.put(Long.toString(s.id), s);
        Song first = by.get(it.ref);
        if (first == null) return r;
        r.add(first);
        List<Song> rest = new ArrayList<>();
        boolean after = false;
        if (around != null)
            for (Item i : around) {
                Song s = i.kind == Wire.LOCAL ? by.get(i.ref) : null;
                if (s == first) after = true;
                else if (s != null && after) r.add(s);
                else if (s != null) rest.add(s);
            }
        r.addAll(rest);
        if (r.size() < 3) {  // tek şarkı seçildi: aynı klasörden sürsün
            rest.clear();
            for (Song s : all) if (s.bucket == first.bucket && !r.contains(s)) rest.add(s);
            Collections.shuffle(rest);
            r.addAll(rest);
        }
        return r;
    }
}
