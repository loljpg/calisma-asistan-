package tr.daxen.futbol;

import android.app.AlertDialog;
import android.content.Context;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.text.InputFilter;
import android.text.InputType;
import android.text.Spanned;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.BaseAdapter;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ListView;
import android.widget.TextView;

import java.nio.charset.StandardCharsets;

/**
 * İsim düzenleme: takım listesi → takım → oyuncular. Bir ada dokununca yeni ad yazılır; CYD kaydeder
 * (kartın belleğinde kalır) ve maçta, kadro ekranında o ad görünür. "Varsayılan" asıl ada döndürür.
 * Paketler: 'N' / 'E' gider, 'L' / 'G' gelir (firmware/src/apps/games/futbol/fb_proto.h).
 */
final class NamesView extends LinearLayout {
    interface Host {
        void closeNames();
    }

    private final Link link;
    private final Host host;
    private final TextView title, status;
    private final ListView list;
    private final Adapter adapter = new Adapter();
    private int team = -1;  // −1: takım listesi
    private long askedAt;

    NamesView(Context c, Link link, Host host) {
        super(c);
        this.link = link;
        this.host = host;
        setOrientation(VERTICAL);
        setBackgroundColor(Color.rgb(18, 20, 22));
        int pad = dp(12);
        setPadding(pad, pad, pad, pad);

        LinearLayout bar = new LinearLayout(c);
        bar.setOrientation(HORIZONTAL);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        Button back = button(c, "‹ Geri");
        back.setOnClickListener(v -> back());
        bar.addView(back);
        title = new TextView(c);
        title.setTextColor(Color.WHITE);
        title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 20);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        title.setPadding(dp(14), 0, 0, 0);
        bar.addView(title, new LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        Button reload = button(c, "Yenile");
        reload.setOnClickListener(v -> ask());
        bar.addView(reload);
        addView(bar);

        status = new TextView(c);
        status.setTextColor(Color.rgb(160, 170, 165));
        status.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
        status.setPadding(0, dp(6), 0, dp(6));
        addView(status);

        list = new ListView(c);
        list.setAdapter(adapter);
        list.setDividerHeight(dp(1));
        list.setOnItemClickListener((pa, v, pos, id) -> tap(pos));
        addView(list, new LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));
    }

    private int dp(float v) {
        return Math.round(v * getResources().getDisplayMetrics().density);
    }

    private Button button(Context c, String s) {
        Button b = new Button(c);
        b.setText(s);
        b.setAllCaps(false);
        b.setTextColor(Color.WHITE);
        GradientDrawable g = new GradientDrawable();
        g.setColor(Color.rgb(48, 52, 56));
        g.setCornerRadius(dp(18));
        b.setBackground(g);
        b.setPadding(dp(16), 0, dp(16), 0);
        return b;
    }

    /** Görünüm açılınca: takım listesi istenir. */
    void open() {
        team = -1;
        ask();
        refresh();
    }

    private void ask() {
        askedAt = System.currentTimeMillis();
        if (link.connected) link.askNames(team < 0 ? 255 : team);
        refresh();
    }

    void back() {
        if (team >= 0) {
            team = -1;
            ask();
        } else {
            host.closeNames();
        }
    }

    /** CYD'den liste geldi (arayüz görevinde çağrılır). */
    void refresh() {
        tick();
        adapter.notifyDataSetChanged();
    }

    /** Yalnız başlık ve durum yazısı (bağlantı değişince, saniyede birkaç kez). */
    void tick() {
        if (team < 0) {
            title.setText("İsimler · takımlar");
        } else {
            title.setText(link.squadTeam == team ? link.squadName : "Kadro");
        }
        boolean waiting = team < 0 ? link.teams.length == 0 : link.squadTeam != team;
        long now = System.currentTimeMillis();
        if (waiting && link.connected && now - askedAt > 1500) {  // kayıp paket ya da sonradan bağlanma: yeniden sor
            askedAt = now;
            link.askNames(team < 0 ? 255 : team);
        }
        if (!link.connected) status.setText("Önce karta bağlan: kart PFE 13'te ve telefon aynı Wi-Fi'de olmalı.");
        else if (waiting) status.setText("Karttan alınıyor…");
        else if (team < 0) status.setText("Bir takım seç. Değiştirilen adlar kartta saklanır; maçta ve kadro ekranında görünür.");
        else if (link.squadResult == 0) status.setText("Ad kaydedilemedi (en çok 19 harf, boş olamaz ya da yer kalmadı).");
        else if (link.squadResult == 1) status.setText("Kaydedildi. Bir ada dokun: değiştir ya da varsayılana döndür.");
        else status.setText("Bir ada dokun: değiştir ya da varsayılana döndür. * değiştirilmiş ad.");
    }

    private void tap(int pos) {
        if (team < 0) {
            Link.Team[] ts = link.teams;
            if (pos >= ts.length) return;
            team = pos;
            ask();
            return;
        }
        if (link.squadTeam != team) return;
        if (pos == 0) edit(255, link.squadName, "Takım adı");
        else {
            Link.Player[] ps = link.squad;
            if (pos - 1 < ps.length) {
                Link.Player p = ps[pos - 1];
                edit(p.idx, p.name, p.num + " · " + Proto.POS[Math.min(p.pos, 3)]);
            }
        }
    }

    private void edit(int idx, String cur, String what) {
        Context c = getContext();
        EditText e = new EditText(c);
        e.setText(cur);
        e.setSelectAllOnFocus(true);
        e.setSingleLine(true);
        e.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_CAP_WORDS);
        e.setFilters(new InputFilter[]{new Utf8Max(19)});
        final int t = team;
        new AlertDialog.Builder(c, android.R.style.Theme_Material_Dialog_Alert)
                .setTitle(what)
                .setView(e)
                .setPositiveButton("Kaydet", (d, w) -> {
                    String s = e.getText().toString().trim();
                    if (!s.isEmpty()) send(t, idx, s);
                })
                .setNeutralButton("Varsayılan", (d, w) -> send(t, idx, ""))
                .setNegativeButton("Vazgeç", null)
                .show();
    }

    private void send(int t, int idx, String s) {
        link.squadTeam = -1;  // yanıt gelene dek bekleniyor
        askedAt = System.currentTimeMillis();
        link.editName(t, idx, s);
        refresh();
    }

    /** UTF-8 bayt sınırı (CYD adı 19 bayta dek saklar; Türkçe harfler 2 bayt). */
    private static final class Utf8Max implements InputFilter {
        final int max;

        Utf8Max(int max) {
            this.max = max;
        }

        @Override
        public CharSequence filter(CharSequence src, int start, int end, Spanned dst, int ds, int de) {
            String keep = dst.subSequence(0, ds).toString() + dst.subSequence(de, dst.length());
            int room = max - keep.getBytes(StandardCharsets.UTF_8).length;
            StringBuilder out = new StringBuilder();
            for (int i = start; i < end; ) {
                int cp = Character.codePointAt(src, i);
                int n = new String(Character.toChars(cp)).getBytes(StandardCharsets.UTF_8).length;
                if (n > room || Character.isISOControl(cp)) break;
                out.appendCodePoint(cp);
                room -= n;
                i += Character.charCount(cp);
            }
            return out.length() == end - start ? null : out.toString();
        }
    }

    private final class Adapter extends BaseAdapter {
        @Override
        public int getCount() {
            if (team < 0) return link.teams.length;
            return link.squadTeam == team ? link.squad.length + 1 : 0;
        }

        @Override
        public Object getItem(int i) {
            return i;
        }

        @Override
        public long getItemId(int i) {
            return i;
        }

        @Override
        public View getView(int i, View v, ViewGroup parent) {
            TextView tv = v instanceof TextView ? (TextView) v : new TextView(getContext());
            tv.setTextColor(Color.WHITE);
            tv.setTextSize(TypedValue.COMPLEX_UNIT_SP, 17);
            tv.setPadding(dp(10), dp(12), dp(10), dp(12));
            tv.setCompoundDrawablePadding(dp(10));
            if (team < 0) {
                Link.Team[] ts = link.teams;
                if (i < ts.length) {
                    tv.setText(ts[i].name);
                    GradientDrawable sw = new GradientDrawable();
                    sw.setColor(ts[i].col);
                    sw.setStroke(dp(1), Color.rgb(90, 95, 100));
                    sw.setSize(dp(18), dp(18));
                    tv.setCompoundDrawablesRelativeWithIntrinsicBounds(sw, null, null, null);
                }
            } else {
                tv.setCompoundDrawablesRelativeWithIntrinsicBounds(null, null, null, null);
                if (i == 0) {
                    tv.setText("Takım adı: " + link.squadName);
                    tv.setTypeface(Typeface.DEFAULT_BOLD);
                } else {
                    tv.setTypeface(Typeface.DEFAULT);
                    Link.Player[] ps = link.squad;
                    if (i - 1 < ps.length) {
                        Link.Player p = ps[i - 1];
                        tv.setText(String.format("%2d  %s   %s%s", p.num, Proto.POS[Math.min(p.pos, 3)], p.name, p.changed ? " *" : ""));
                    }
                }
            }
            return tv;
        }
    }
}
