package com.tabnux.app;

import android.content.Context;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

/** ตำแหน่งไฟล์ และการสั่งงาน Debian ผ่าน proot */
final class Linux {
    final File files, proot, tmp, rootfs, ready, log;

    Linux(Context c) {
        files = c.getFilesDir();
        proot = new File(files, "proot");
        tmp = new File(files, "tmp");
        rootfs = new File(files, "rootfs");
        ready = new File(files, "rootfs.v4");
        log = new File(files, "session.log");
    }

    void prepare(Context c) throws Exception {
        proot.mkdirs();
        tmp.mkdirs();
        for (String name : new String[]{"proot", "loader", "libtalloc.so.2", "libandroid-shmem.so"}) {
            File f = new File(proot, name);
            try (InputStream in = c.getAssets().open("proot/" + name);
                 OutputStream os = new FileOutputStream(f)) {
                byte[] buf = new byte[65536];
                for (int n; (n = in.read(buf)) > 0; ) os.write(buf, 0, n);
            }
            if (!f.setExecutable(true)) throw new Exception("ตั้งสิทธิ์รันไม่ได้: " + name);
        }
    }

    ProcessBuilder shell(String script) {
        ProcessBuilder pb = new ProcessBuilder(
                new File(proot, "proot").getPath(), "-0", "--link2symlink", "--kill-on-exit",
                "-r", rootfs.getPath(), "-b", "/dev", "-b", "/proc", "-b", "/sys",
                "-b", tmp.getPath() + ":/dev/shm", "-w", "/root",
                "/usr/bin/env", "-i", "HOME=/root", "USER=root", "LANG=C.UTF-8", "TZ=" + timeZone(),
                "PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin",
                "/bin/sh", "-c", script);
        File download = android.os.Environment.getExternalStoragePublicDirectory(
                android.os.Environment.DIRECTORY_DOWNLOADS);
        if (download.canRead()) {
            int at = pb.command().indexOf("-w");
            pb.command().addAll(at, java.util.Arrays.asList("-b", download.getPath() + ":/root/Download"));
        }
        pb.environment().put("LD_LIBRARY_PATH", proot.getPath());
        pb.environment().put("PROOT_LOADER", new File(proot, "loader").getPath());
        pb.environment().put("PROOT_TMP_DIR", tmp.getPath());
        return pb.redirectErrorStream(true);
    }

    // เวลาท้องถิ่นของเครื่อง ในรูปแบบที่ไม่ต้องพึ่งฐานข้อมูลเขตเวลา
    private static String timeZone() {
        int minutes = java.util.TimeZone.getDefault().getOffset(System.currentTimeMillis()) / 60000;
        int a = Math.abs(minutes);
        return String.format(java.util.Locale.US, "<%c%02d%02d>%c%d:%02d", minutes < 0 ? '-' : '+', a / 60, a % 60,
                minutes < 0 ? '+' : '-', a / 60, a % 60);
    }

    String tail() {
        try (java.io.RandomAccessFile r = new java.io.RandomAccessFile(log, "r")) {
            byte[] buf = new byte[(int) Math.min(r.length(), 20000)];
            r.seek(r.length() - buf.length);
            r.readFully(buf);
            StringBuilder kept = new StringBuilder();
            for (String line : new String(buf, "UTF-8").split("\n"))
                if (!line.startsWith("[BOX64]")) kept.append(line).append('\n');
            return kept.substring(Math.max(0, kept.length() - 900));
        } catch (Exception e) {
            return "(ไม่มีบันทึก)";
        }
    }
}
