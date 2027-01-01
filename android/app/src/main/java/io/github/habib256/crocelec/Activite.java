// CrocElec — © 2026-2027 VERHILLE Arnaud — Licence GNU GPL version 3 (fichier LICENSE)

package io.github.habib256.crocelec;

import android.annotation.SuppressLint;
import android.app.AlertDialog;
import android.app.NativeActivity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.database.Cursor;
import android.graphics.Insets;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.text.InputType;
import android.text.method.DigitsKeyListener;
import android.view.KeyCharacterMap;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.Toast;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.Charset;
import java.util.Arrays;

/**
 * Ce que src/Android.cpp ne peut pas faire seul : ouvrir le clavier, choisir un
 * fichier, connaître les bords couverts par le système. Tout le reste est en C++.
 *
 * Les méthodes sans « static » sont appelées par le fil du programme ; elles
 * repassent par celui de l'interface. Les « native » font le chemin inverse.
 */
public class Activite extends NativeActivity {

    static { System.loadLibrary("crocelec"); }

    private static native void marges(int gauche, int haut, int droite, int bas);
    private static native void reponse(byte[] cle, byte[] valeur);
    private static native void fichierRecu(byte[] nom, byte[] contenu);

    private static final Charset UTF8 = Charset.forName("UTF-8");
    private static final int OUVRIR = 1, EXPORTER = 2;
    private static final int TAILLE_MAX = 1 << 20;   // un montage pèse quelques kilo-octets

    private byte[] aExporter;
    private AlertDialog saisie;

    @Override
    protected void onCreate(Bundle etat) {
        super.onCreate(etat);
        getWindow().getDecorView().setOnApplyWindowInsetsListener(new View.OnApplyWindowInsetsListener() {
            @Override
            public WindowInsets onApplyWindowInsets(View vue, WindowInsets bords) {
                noterMarges(bords);
                return vue.onApplyWindowInsets(bords);
            }
        });
    }

    @SuppressWarnings("deprecation")     // avant Android 11
    private static void noterMarges(WindowInsets bords) {
        if (Build.VERSION.SDK_INT >= 30) {
            Insets b = bords.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
            marges(b.left, b.top, b.right, b.bottom);
        } else {
            marges(bords.getSystemWindowInsetLeft(), bords.getSystemWindowInsetTop(),
                   bords.getSystemWindowInsetRight(), bords.getSystemWindowInsetBottom());
        }
    }

    /** Lancé par packaging/android/essayer.sh. */
    boolean essai() { return getIntent().getBooleanExtra("essai", false); }

    void arrierePlan() {
        runOnUiThread(new Runnable() {
            @Override public void run() { moveTaskToBack(true); }
        });
    }

    /** Le caractère d'une touche d'un clavier physique, 0 s'il n'y en a pas. */
    int caractere(int appareil, int code, int modificateurs) {
        int c = KeyCharacterMap.load(appareil).get(code, modificateurs);
        return (c & KeyCharacterMap.COMBINING_ACCENT) != 0 ? 0 : c;
    }

    // ─── Saisie d'un nombre ou d'un nom ─────────────────────────────────

    void demander(final byte[] cle, final byte[] question, final byte[] valeur, final boolean nombre) {
        runOnUiThread(new Runnable() {
            @Override public void run() { montrerSaisie(cle, new String(question, UTF8), new String(valeur, UTF8), nombre); }
        });
    }

    private void montrerSaisie(final byte[] cle, String question, String valeur, boolean nombre) {
        if (isFinishing() || (saisie != null && saisie.isShowing())) return;
        final EditText champ = new EditText(this);
        champ.setSingleLine(true);
        if (nombre) {
            champ.setInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL | InputType.TYPE_NUMBER_FLAG_SIGNED);
            champ.setKeyListener(DigitsKeyListener.getInstance("0123456789,.-"));    // la virgule française aussi
        } else {
            champ.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        }
        champ.setImeOptions(EditorInfo.IME_ACTION_DONE | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        champ.setText(valeur);
        champ.selectAll();
        final AlertDialog boite = new AlertDialog.Builder(this)
                .setTitle(question)
                .setView(avecMarge(champ))
                .setPositiveButton("OK", (d, b) -> reponse(cle, champ.getText().toString().trim().getBytes(UTF8)))
                .setNegativeButton("Annuler", null)
                .create();
        champ.setOnEditorActionListener((v, action, e) -> {
            boite.getButton(AlertDialog.BUTTON_POSITIVE).performClick();
            return true;
        });
        boite.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        saisie = boite;
        boite.show();
        champ.requestFocus();
    }

    private View avecMarge(View v) {
        int m = Math.round(20 * getResources().getDisplayMetrics().density);
        FrameLayout cadre = new FrameLayout(this);
        cadre.setPadding(m, m / 4, m, 0);
        cadre.addView(v);
        return cadre;
    }

    // ─── Montages rangés dans l'application ─────────────────────────────

    /** Visible par USB quand l'appareil le permet, et sans permission à demander. */
    private File dossier() {
        File d = getExternalFilesDir("montages");
        if (d == null) d = new File(getFilesDir(), "montages");
        d.mkdirs();
        return d;
    }

    private static String nomPropre(String nom) {
        String n = nom.replaceAll("[\\\\/:*?\"<>|\\p{Cntrl}]", "_");
        return n.startsWith(".") ? "_" + n : n;
    }

    /** Écrit à côté puis renomme : jamais de montage à moitié écrit. */
    boolean ranger(byte[] nom, byte[] contenu) {
        File voulu = new File(dossier(), nomPropre(new String(nom, UTF8)));
        File neuf = new File(voulu.getPath() + ".neuf");
        try (OutputStream f = new FileOutputStream(neuf)) {
            f.write(contenu);
        } catch (IOException e) {
            neuf.delete();
            return false;
        }
        return neuf.renameTo(voulu);
    }

    void ouvrir() {
        runOnUiThread(new Runnable() {
            @Override public void run() { montrerMontages(); }
        });
    }

    private void montrerMontages() {
        final File[] fichiers = dossier().listFiles((d, n) -> n.endsWith(".croc"));
        if (fichiers == null || fichiers.length == 0) { choisirAilleurs(); return; }
        Arrays.sort(fichiers, (a, b) -> Long.compare(b.lastModified(), a.lastModified()));   // le dernier d'abord
        String[] noms = new String[fichiers.length];
        for (int k = 0; k < noms.length; ++k) noms[k] = fichiers[k].getName();
        final AlertDialog boite = new AlertDialog.Builder(this)
                .setTitle("Ouvrir un montage")
                .setItems(noms, (d, k) -> recevoir(Uri.fromFile(fichiers[k]), noms[k]))
                .setNeutralButton("Autre fichier…", (d, b) -> choisirAilleurs())
                .setNegativeButton("Annuler", null)
                .create();
        boite.show();
        boite.getListView().setOnItemLongClickListener((liste, vue, k, id) -> {
            boite.dismiss();
            actions(fichiers[k]);
            return true;
        });
        Toast.makeText(this, "Appui long sur un montage : le copier ou le supprimer", Toast.LENGTH_SHORT).show();
    }

    private void actions(final File f) {
        new AlertDialog.Builder(this)
                .setTitle(f.getName())
                .setItems(new String[] {"Copier ailleurs…", "Supprimer"}, (d, k) -> {
                    if (k == 1) { confirmerSuppression(f); return; }
                    try (InputStream s = new FileInputStream(f)) {
                        demanderEndroit(f.getName(), lire(s), "application/octet-stream");
                    } catch (IOException e) {
                        signaler("Lecture impossible");
                    }
                })
                .show();
    }

    private void confirmerSuppression(final File f) {
        new AlertDialog.Builder(this)
                .setMessage("Supprimer " + f.getName() + " ?")
                .setPositiveButton("Supprimer", (d, b) -> { if (!f.delete()) signaler("Suppression impossible"); })
                .setNegativeButton("Annuler", null)
                .show();
    }

    // ─── Fichiers d'ailleurs, par le sélecteur d'Android ────────────────

    @SuppressLint("InlinedApi")
    private void choisirAilleurs() {
        // Pas de filtre « .croc » : Android ne connaît pas cette extension.
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*");
        lancer(i, OUVRIR);
    }

    void exporter(final byte[] nom, final byte[] contenu, final String type) {
        runOnUiThread(new Runnable() {
            @Override public void run() { demanderEndroit(nomPropre(new String(nom, UTF8)), contenu, type); }
        });
    }

    private void demanderEndroit(String nom, byte[] contenu, String type) {
        aExporter = contenu;
        Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                .setType(type).putExtra(Intent.EXTRA_TITLE, nom);
        lancer(i, EXPORTER);
    }

    private void lancer(Intent i, int demande) {
        try {
            startActivityForResult(i, demande);
        } catch (ActivityNotFoundException e) {
            signaler("Cet appareil n'a pas de sélecteur de fichiers");
        }
    }

    @Override
    protected void onActivityResult(int demande, int resultat, Intent donnees) {
        super.onActivityResult(demande, resultat, donnees);
        Uri uri = resultat == RESULT_OK && donnees != null ? donnees.getData() : null;
        if (demande == OUVRIR && uri != null) recevoir(uri, nomDe(uri));
        if (demande == EXPORTER) {
            byte[] contenu = aExporter;
            aExporter = null;
            if (uri == null) return;
            try (OutputStream f = contenu == null ? null : getContentResolver().openOutputStream(uri)) {
                if (f == null) throw new IOException();
                f.write(contenu);
                signaler("Enregistré : " + nomDe(uri));
            } catch (IOException | RuntimeException e) {
                signaler("Enregistrement impossible");
            }
        }
    }

    private void recevoir(Uri uri, String nom) {
        try (InputStream f = getContentResolver().openInputStream(uri)) {
            if (f == null) throw new IOException();
            fichierRecu(nom.getBytes(UTF8), lire(f));
        } catch (IOException | RuntimeException e) {     // RuntimeException : droit retiré, service absent
            signaler("Lecture impossible : " + nom);
        }
    }

    /** Au-delà d'un mégaoctet, l'élève s'est trompé de fichier : vide, refusé proprement. */
    private static byte[] lire(InputStream f) throws IOException {
        ByteArrayOutputStream t = new ByteArrayOutputStream();
        byte[] bloc = new byte[16384];
        for (int n; (n = f.read(bloc)) > 0; ) {
            t.write(bloc, 0, n);
            if (t.size() > TAILLE_MAX) return new byte[0];
        }
        return t.toByteArray();
    }

    private String nomDe(Uri uri) {
        try (Cursor c = getContentResolver().query(uri, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (c != null && c.moveToFirst() && c.getString(0) != null) return c.getString(0);
        } catch (RuntimeException e) {
            // Le fournisseur ne sait pas répondre : le dernier morceau de l'adresse suffira.
        }
        return uri.getLastPathSegment() == null ? "montage" : uri.getLastPathSegment();
    }

    private void signaler(String texte) { Toast.makeText(this, texte, Toast.LENGTH_LONG).show(); }
}
