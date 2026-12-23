package tr.daxen.muzik;

import org.json.JSONException;
import org.json.JSONObject;

/** Çalınabilir bir şey: müzik uygulamasında aranacak şarkı, radyo ya da telefondaki dosya. Karttaki listenin satırı. */
final class Item {
    /** Wire.SONG, RADIO, LOCAL */
    final int kind;
    final String title, sub;
    /** SONG: uygulamaya verilecek arama · RADIO: yayın adresi · LOCAL: "id" ya da "klasor:<id>" */
    final String ref;
    final boolean playlist;

    Item(int kind, String title, String sub, String ref, boolean playlist) {
        this.kind = kind;
        this.title = title;
        this.sub = sub;
        this.ref = ref;
        this.playlist = playlist;
    }

    Wire.Row row() {
        return new Wire.Row(kind, title, sub);
    }

    String save() {
        try {
            return new JSONObject().put("k", kind).put("t", title).put("s", sub).put("r", ref).put("p", playlist).toString();
        } catch (JSONException e) {
            return "";
        }
    }

    static Item load(String s) {
        try {
            JSONObject o = new JSONObject(s);
            return new Item(o.getInt("k"), o.getString("t"), o.getString("s"), o.getString("r"), o.getBoolean("p"));
        } catch (JSONException | NullPointerException e) {
            return null;
        }
    }
}
