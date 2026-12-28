package com.tabnux.app;

import android.app.Activity;
import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.Intent;
import android.os.Bundle;
import android.os.StatFs;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;

import java.io.File;
import java.io.InputStream;
import java.io.OutputStream;

public class MainActivity extends Activity {
    private TextView status;
    private ProgressBar bar;
    private Button button, chrome;
    private static final String CHROME_URL =
            "https://dl.google.com/dl/chrome/install/googlechromestandaloneenterprise_arm64.msi";
    private Linux linux;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        linux = new Linux(this);
        Thread.UncaughtExceptionHandler old = Thread.getDefaultUncaughtExceptionHandler();
        File crash = new File(getFilesDir(), "crash.txt");
        Thread.setDefaultUncaughtExceptionHandler((t, error) -> {
            try (java.io.PrintStream out = new java.io.PrintStream(crash, "UTF-8")) {
                error.printStackTrace(out);
            } catch (Exception ignored) {
                // จดไม่ได้ก็ปล่อยให้ระบบจัดการ
            }
            if (old != null) old.uncaughtException(t, error);
        });
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(48, 48, 48, 48);

        TextView title = new TextView(this);
        title.setText("Tabnux  —  รุ่น 1.8");
        title.setTextSize(28);
        root.addView(title);

        button = new Button(this);
        button.setOnClickListener(v -> {
            if (linux.ready.exists()) startActivity(new Intent(this, DisplayActivity.class));
            else install();
        });
        root.addView(button);

        chrome = new Button(this);
        chrome.setText("ทดสอบ Google Chrome");
        chrome.setOnClickListener(v -> openChrome());
        root.addView(chrome);

        Button storage = new Button(this);
        storage.setText("พื้นที่และคลาวด์");
        storage.setOnClickListener(v -> startActivity(new Intent(this, StorageActivity.class)));
        root.addView(storage);

        bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setMax(100);
        bar.setVisibility(ProgressBar.GONE);
        root.addView(bar);

        status = new TextView(this);
        status.setTextSize(18);
        root.addView(status);
        setContentView(root);
        refresh();
        // ให้ Windows เห็นโฟลเดอร์ Download เป็นไดรฟ์ D:
        requestPermissions(new String[]{android.Manifest.permission.READ_EXTERNAL_STORAGE,
                android.Manifest.permission.WRITE_EXTERNAL_STORAGE}, 1);
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (button.isEnabled()) showLastCrash();
    }

    private void showLastCrash() {
        String report = "";
        File crash = new File(getFilesDir(), "crash.txt");
        if (crash.exists()) report = "Java: " + read(crash);
        if (android.os.Build.VERSION.SDK_INT >= 30) {
            ActivityManager am = (ActivityManager) getSystemService(ACTIVITY_SERVICE);
            for (ApplicationExitInfo e : am.getHistoricalProcessExitReasons(getPackageName(), 0, 5)) {
                int r = e.getReason();
                if (r == ApplicationExitInfo.REASON_USER_REQUESTED || r == ApplicationExitInfo.REASON_USER_STOPPED
                        || r == ApplicationExitInfo.REASON_EXIT_SELF || r == ApplicationExitInfo.REASON_OTHER
                        || r == ApplicationExitInfo.REASON_PACKAGE_UPDATED) continue;
                if (System.currentTimeMillis() - e.getTimestamp() > 3600_000) break;
                report += "\nรหัสสาเหตุ " + r + " สถานะ " + e.getStatus() + " " + e.getDescription()
                        + "\nเวลา " + new java.text.SimpleDateFormat("HH:mm:ss").format(e.getTimestamp());
                break;
            }
        }
        if (report.isEmpty()) return;
        status.setText(status.getText() + "\n\n⚠️ แอปเคยปิดเอง (แคปหน้านี้ส่งได้เลย)\n" + report.trim()
                + "\nRAM ว่างต่ำสุด: " + read(new File(getFilesDir(), "mem.txt")));
    }

    private static String read(File f) {
        try (java.io.RandomAccessFile r = new java.io.RandomAccessFile(f, "r")) {
            byte[] buf = new byte[(int) Math.min(r.length(), 800)];
            r.readFully(buf);
            return new String(buf, "UTF-8");
        } catch (Exception e) {
            return "-";
        }
    }

    private void openChrome() {
        new File(getFilesDir(), "crash.txt").delete();
        File msi = new File(linux.rootfs, "root/chrome.msi");
        Intent open = new Intent(this, DisplayActivity.class).putExtra("chrome", true);
        if (msi.exists() || new File(linux.rootfs, "root/.wine/drive_c/Chrome/chrome.exe").exists()) {
            startActivity(open);
            return;
        }
        if (freeGb() < 2.0) {
            status.setText("⚠️ พื้นที่ไม่พอ ต้องมีที่ว่างอย่างน้อย 2 GB สำหรับ Chrome");
            return;
        }
        new android.app.AlertDialog.Builder(this)
                .setTitle("ดาวน์โหลด Chrome จาก Google")
                .setMessage("ใช้ข้อมูลประมาณ 150 MB และเป็นไปตามข้อกำหนดการใช้งานของ Google\n"
                        + "Chrome ใน Tabnux ต้องปิดระบบป้องกัน (sandbox) จึงใช้ทดสอบเท่านั้น อย่าล็อกอินบัญชีสำคัญ")
                .setPositiveButton("ดาวน์โหลด", (d, w) -> download(msi, open))
                .setNegativeButton("ยกเลิก", null)
                .show();
    }

    private void download(File target, Intent open) {
        button.setEnabled(false);
        chrome.setEnabled(false);
        bar.setVisibility(ProgressBar.VISIBLE);
        bar.setProgress(0);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        new Thread(() -> {
            File part = new File(target.getPath() + ".part");
            try {
                java.net.HttpURLConnection c =
                        (java.net.HttpURLConnection) new java.net.URL(CHROME_URL).openConnection();
                c.setConnectTimeout(30000);
                c.setReadTimeout(30000);
                if (c.getResponseCode() != 200) throw new Exception("เซิร์ฟเวอร์ตอบ " + c.getResponseCode());
                long total = c.getContentLengthLong(), got = 0;
                int shown = -1;
                try (InputStream in = c.getInputStream();
                     OutputStream os = new java.io.FileOutputStream(part)) {
                    byte[] buf = new byte[65536];
                    for (int n; (n = in.read(buf)) > 0; ) {
                        os.write(buf, 0, n);
                        got += n;
                        int percent = total > 0 ? (int) (got * 100 / total) : 0;
                        if (percent != shown) {
                            shown = percent;
                            runOnUiThread(() -> {
                                bar.setProgress(percent);
                                status.setText("กำลังดาวน์โหลด Chrome " + percent + "%");
                            });
                        }
                    }
                }
                if (total > 0 && got != total) throw new Exception("ดาวน์โหลดไม่ครบ");
                if (!part.renameTo(target)) throw new Exception("บันทึกไฟล์ไม่ได้");
                runOnUiThread(() -> {
                    status.setText("ดาวน์โหลดเสร็จ 100%");
                    startActivity(open);
                });
            } catch (Exception e) {
                part.delete();
                runOnUiThread(() -> status.setText("❌ ดาวน์โหลดไม่สำเร็จ: " + e.getMessage()));
            }
            runOnUiThread(() -> {
                button.setEnabled(true);
                chrome.setEnabled(true);
            });
        }).start();
    }

    private double freeGb() {
        return new StatFs(getFilesDir().getPath()).getAvailableBytes() / 1073741824.0;
    }

    private void refresh() {
        button.setText(linux.ready.exists() ? "เปิด Windows" : "ติดตั้งระบบ");
        chrome.setVisibility(linux.ready.exists() ? Button.VISIBLE : Button.GONE);
        status.setText(String.format("พื้นที่ว่าง: %.1f GB", freeGb()));
    }

    private void install() {
        if (freeGb() < 4.0) {
            status.setText(String.format("⚠️ พื้นที่ไม่พอ ต้องมีที่ว่างอย่างน้อย 4 GB (ตอนนี้ %.1f GB)", freeGb()));
            return;
        }
        button.setEnabled(false);
        bar.setVisibility(ProgressBar.VISIBLE);
        bar.setProgress(0);
        status.setText("กำลังเตรียม...");
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        new Thread(() -> {
            try {
                unpack();
                runOnUiThread(() -> {
                    refresh();
                    bar.setProgress(100);
                    status.setText("ติดตั้งเสร็จ 100% กด \"เปิด Windows\" ได้เลย");
                });
            } catch (Exception e) {
                runOnUiThread(() -> status.setText("❌ ติดตั้งไม่สำเร็จ: " + e.getMessage()));
            }
            runOnUiThread(() -> button.setEnabled(true));
        }).start();
    }

    private void unpack() throws Exception {
        linux.prepare(this);
        new File(linux.files, "rootfs.ok").delete();
        new File(linux.files, "rootfs.v3").delete();
        new ProcessBuilder("/system/bin/rm", "-rf", linux.rootfs.getPath()).start().waitFor();
        linux.rootfs.mkdirs();
        long total;
        try (android.content.res.AssetFileDescriptor fd = getAssets().openFd("rootfs.bin")) {
            total = fd.getLength();
        }
        Process tar = new ProcessBuilder("/system/bin/tar", "-xzf", "-", "-C", linux.rootfs.getPath())
                .redirectErrorStream(true).redirectOutput(linux.log).start();
        try (InputStream in = getAssets().open("rootfs.bin");
             OutputStream os = tar.getOutputStream()) {
            byte[] buf = new byte[65536];
            long sent = 0;
            int shown = -1;
            for (int n; (n = in.read(buf)) > 0; ) {
                os.write(buf, 0, n);
                sent += n;
                int percent = (int) Math.min(99, sent * 100 / total);
                if (percent != shown) {
                    shown = percent;
                    runOnUiThread(() -> {
                        bar.setProgress(percent);
                        status.setText("กำลังติดตั้งระบบ " + percent + "%");
                    });
                }
            }
        }
        int code = tar.waitFor();
        if (code != 0) throw new Exception("แตกไฟล์ไม่สำเร็จ รหัส " + code + "\n" + linux.tail());
        if (!linux.ready.createNewFile()) throw new Exception("บันทึกสถานะไม่ได้");
    }
}
