package com.tabnux.app;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.Environment;
import android.os.StatFs;
import android.provider.OpenableColumns;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/** พื้นที่ในเครื่อง: ฝากไฟล์ขึ้นคลาวด์ ดึงกลับ และเตือนเมื่อไฟล์ใหญ่เกิน (ใช้หน้าเลือกไฟล์ของ Android) */
public class StorageActivity extends Activity {
    private static final int SAVE = 1, LOAD = 2;
    private static final long MARGIN = 1L << 30;        // เหลือเผื่อให้ระบบ 1 GB

    private TextView summary, status;
    private ProgressBar bar;
    private LinearLayout list;
    private File pending;           // ไฟล์ที่กำลังเลือกที่ฝาก
    private boolean busy;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (state != null && state.getString("pending") != null) pending = new File(state.getString("pending"));
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(48, 48, 48, 48);

        summary = text(root, 22);
        Button load = new Button(this);
        load.setText("⬇ ดึงไฟล์กลับจากคลาวด์");
        load.setOnClickListener(v -> {
            if (busy) return;
            Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE);
            pick.setType("*/*");
            startActivityForResult(pick, LOAD);
        });
        root.addView(load);
        bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setMax(100);
        bar.setVisibility(ProgressBar.GONE);
        root.addView(bar);
        status = text(root, 18);

        list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        ScrollView scroll = new ScrollView(this);
        scroll.addView(list);
        root.addView(scroll);
        setContentView(root);
    }

    @Override
    protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        if (pending != null) state.putString("pending", pending.getPath());
    }

    @Override
    protected void onResume() {
        super.onResume();
        refresh();
    }

    private TextView text(LinearLayout parent, int size) {
        TextView t = new TextView(this);
        t.setTextSize(size);
        parent.addView(t);
        return t;
    }

    private static File download() {
        return Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS);
    }

    private long free() {
        return new StatFs(getFilesDir().getPath()).getAvailableBytes();
    }

    private static String size(long bytes) {
        if (bytes >= 1L << 30) return String.format(Locale.US, "%.1f GB", bytes / 1073741824.0);
        return String.format(Locale.US, "%.1f MB", bytes / 1048576.0);
    }

    private void refresh() {
        long free = free(), total = new StatFs(getFilesDir().getPath()).getTotalBytes();
        summary.setText("พื้นที่ว่าง " + size(free) + " จาก " + size(total)
                + (free < 2 * MARGIN ? "\n⚠️ พื้นที่เหลือน้อย ควรฝากไฟล์ใหญ่ขึ้นคลาวด์แล้วลบออก" : ""));
        list.removeAllViews();
        List<File> files = new ArrayList<>();
        List<String> names = new ArrayList<>();
        collect(download(), "D:  ", 3, files, names);
        Linux linux = new Linux(this);
        collect(new File(linux.rootfs, "root/.wine/drive_c/users/root/Downloads"), "Windows Downloads:  ", 3,
                files, names);
        List<Integer> order = new ArrayList<>();
        for (int i = 0; i < files.size(); i++) order.add(i);
        order.sort((a, b) -> Long.compare(files.get(b).length(), files.get(a).length()));    // ใหญ่สุดก่อน
        if (files.isEmpty()) text(list, 18).setText("ยังไม่มีไฟล์ในโฟลเดอร์ดาวน์โหลด");
        for (int i = 0; i < order.size() && i < 200; i++) {
            File f = files.get(order.get(i));
            String name = names.get(order.get(i));
            boolean sent = getSharedPreferences("cloud", MODE_PRIVATE).getLong(f.getPath(), -1) == f.length();
            Button row = new Button(this);
            row.setAllCaps(false);
            row.setText(size(f.length()) + "   " + name + (sent ? "   ☁ ส่งเข้าคลาวด์แล้ว" : ""));
            row.setOnClickListener(v -> choose(f));
            list.addView(row);
        }
        if (!download().canRead()) status.setText("⚠️ ยังไม่ได้อนุญาตให้อ่านไฟล์ กลับไปหน้าแรกแล้วกดอนุญาต");
    }

    private void collect(File dir, String prefix, int depth, List<File> files, List<String> names) {
        File[] entries = dir.listFiles();
        if (entries == null) return;
        for (File f : entries) {
            if (f.isDirectory()) {
                if (depth > 1) collect(f, prefix + f.getName() + "/", depth - 1, files, names);
            } else if (f.isFile() && !f.getName().endsWith(".part")) {
                files.add(f);
                names.add(prefix + f.getName());
            }
        }
    }

    private void choose(File f) {
        if (busy) return;
        new AlertDialog.Builder(this)
                .setTitle(f.getName() + " (" + size(f.length()) + ")")
                .setPositiveButton("ฝากขึ้นคลาวด์", (d, w) -> upload(f))
                .setNeutralButton("ลบจากเครื่อง", (d, w) -> confirmDelete(f))
                .setNegativeButton("ยกเลิก", null)
                .show();
    }

    private void upload(File f) {
        Runnable pick = () -> {
            pending = f;
            Intent save = new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE);
            save.setType("application/octet-stream");
            save.putExtra(Intent.EXTRA_TITLE, f.getName());
            startActivityForResult(save, SAVE);
        };
        if (f.length() + MARGIN / 2 < free()) pick.run();
        else new AlertDialog.Builder(this)
                .setTitle("พื้นที่อาจไม่พอ")
                .setMessage("แอป Drive ต้องพักไฟล์ไว้ในเครื่องก่อนส่ง จึงอาจต้องมีที่ว่าง " + size(f.length())
                        + " แต่ตอนนี้ว่าง " + size(free()))
                .setPositiveButton("ลองต่อ", (d, w) -> pick.run())
                .setNegativeButton("ยกเลิก", null)
                .show();
    }

    private void confirmDelete(File f) {
        boolean sent = getSharedPreferences("cloud", MODE_PRIVATE).getLong(f.getPath(), -1) == f.length();
        new AlertDialog.Builder(this)
                .setTitle("ลบ " + f.getName() + " ?")
                .setMessage(sent ? "เปิดแอป Drive ดูก่อนว่าไฟล์อัปโหลดครบแล้ว ลบแล้วกู้จากเครื่องไม่ได้"
                        : "ไฟล์นี้ยังไม่ได้ฝากขึ้นคลาวด์ ลบแล้วกู้คืนไม่ได้")
                .setPositiveButton("ลบ", (d, w) -> {
                    status.setText(f.delete() ? "ลบแล้ว" : "❌ ลบไม่ได้");
                    refresh();
                })
                .setNegativeButton("ยกเลิก", null)
                .show();
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        if (result != RESULT_OK || data == null || data.getData() == null) return;
        Uri uri = data.getData();
        if (request == SAVE && pending != null) send(pending, uri);
        if (request == LOAD) fetch(uri);
    }

    private void send(File f, Uri uri) {
        copy("กำลังส่ง " + f.getName(), f.length(), () -> {
            try (InputStream in = new FileInputStream(f);
                 OutputStream out = getContentResolver().openOutputStream(uri, "w")) {
                pump(in, out, f.length(), "กำลังส่ง " + f.getName());
            }
            getSharedPreferences("cloud", MODE_PRIVATE).edit().putLong(f.getPath(), f.length()).apply();
            return "ส่งให้แอปคลาวด์แล้ว มันจะอัปโหลดต่อเบื้องหลัง\n"
                    + "เปิดแอป Drive ดูว่าขึ้นครบก่อน ค่อยลบไฟล์จากเครื่อง";
        });
    }

    private void fetch(Uri uri) {
        String name = "file";
        long length = -1;
        try (Cursor c = getContentResolver().query(uri, null, null, null, null)) {
            if (c != null && c.moveToFirst()) {
                int n = c.getColumnIndex(OpenableColumns.DISPLAY_NAME), s = c.getColumnIndex(OpenableColumns.SIZE);
                if (n >= 0 && c.getString(n) != null) name = c.getString(n);
                if (s >= 0 && !c.isNull(s)) length = c.getLong(s);
            }
        } catch (Exception e) {
            status.setText("❌ อ่านข้อมูลไฟล์ไม่ได้: " + e.getMessage());
            return;
        }
        String safe = name.replace('/', '_');
        long total = length, free = free();
        if (total >= 0 && total > free - MARGIN / 2) {
            new AlertDialog.Builder(this)
                    .setTitle("⚠️ ไฟล์ใหญ่เกินเครื่อง")
                    .setMessage(safe + " ขนาด " + size(total) + " แต่เครื่องว่าง " + size(free)
                            + "\nฝากหรือลบไฟล์อื่นออกก่อน แล้วลองใหม่")
                    .setPositiveButton("ตกลง", null)
                    .show();
            return;
        }
        File target = new File(download(), safe);
        int dot = safe.lastIndexOf('.');
        for (int i = 2; target.exists(); i++)
            target = new File(download(), dot > 0 ? safe.substring(0, dot) + " " + i + safe.substring(dot)
                    : safe + " " + i);
        File done = target, part = new File(target.getPath() + ".part");
        copy("กำลังดึง " + safe, total, () -> {
            try {
                try (InputStream in = getContentResolver().openInputStream(uri);
                     OutputStream out = new FileOutputStream(part)) {
                    pump(in, out, total, "กำลังดึง " + safe);
                }
                if (total >= 0 && part.length() != total) throw new Exception("ได้ไฟล์ไม่ครบ");
                if (!part.renameTo(done)) throw new Exception("บันทึกไฟล์ไม่ได้");
            } finally {
                part.delete();
            }
            return "ดึงกลับแล้ว อยู่ที่ไดรฟ์ D: ชื่อ " + done.getName();
        });
    }

    private interface Job {
        String run() throws Exception;
    }

    private void copy(String label, long total, Job job) {
        busy = true;
        bar.setIndeterminate(total <= 0);
        bar.setProgress(0);
        bar.setVisibility(ProgressBar.VISIBLE);
        status.setText(label);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        new Thread(() -> {
            String message;
            try {
                message = job.run();
            } catch (Exception e) {
                message = "❌ ไม่สำเร็จ: " + e.getMessage();
            }
            String shown = message;
            runOnUiThread(() -> {
                busy = false;
                bar.setVisibility(ProgressBar.GONE);
                getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                status.setText(shown);
                refresh();
            });
        }).start();
    }

    private void pump(InputStream in, OutputStream out, long total, String label) throws Exception {
        if (in == null || out == null) throw new Exception("เปิดไฟล์ไม่ได้");
        byte[] buf = new byte[1 << 16];
        long got = 0;
        int shown = -1;
        for (int n; (n = in.read(buf)) >= 0; ) {
            out.write(buf, 0, n);
            got += n;
            if (total > 0) {
                int percent = (int) (got * 100 / total);
                if (percent != shown) {
                    shown = percent;
                    runOnUiThread(() -> {
                        bar.setProgress(percent);
                        status.setText(label + " " + percent + "%");
                    });
                }
            }
        }
    }
}
