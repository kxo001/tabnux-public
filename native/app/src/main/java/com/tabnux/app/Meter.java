package com.tabnux.app;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/** วัดว่าโปรเซสกลุ่มไหนใช้ CPU เท่าไร (100% = หนึ่งแกน) */
final class Meter {
    private Map<Integer, Long> last = new HashMap<>();
    private long lastTime;

    String sample() {
        Map<Integer, Long> now = new HashMap<>();
        Map<String, Long> groups = new HashMap<>();
        long time = System.nanoTime();
        String[] entries = new File("/proc").list();       // เห็นเฉพาะโปรเซสของแอปเอง
        if (entries == null) return "อ่านข้อมูลไม่ได้";
        for (String entry : entries) {
            if (!entry.matches("[0-9]+")) continue;
            String stat = read("/proc/" + entry + "/stat");
            int open = stat.indexOf('('), close = stat.lastIndexOf(')');
            if (open < 0 || close < open) continue;
            String[] rest = stat.substring(close + 2).split(" ");
            if (rest.length < 13) continue;
            int pid = Integer.parseInt(entry);
            long ticks = Long.parseLong(rest[11]) + Long.parseLong(rest[12]);     // utime + stime
            now.put(pid, ticks);
            Long before = last.get(pid);
            if (before == null) continue;
            String name = group(pid, stat.substring(open + 1, close), read("/proc/" + entry + "/cmdline"));
            Long sum = groups.get(name);
            groups.put(name, (sum == null ? 0 : sum) + ticks - before);
        }
        double seconds = (time - lastTime) / 1e9;
        last = now;
        lastTime = time;
        List<Map.Entry<String, Long>> sorted = new ArrayList<>(groups.entrySet());
        sorted.sort((a, b) -> Long.compare(b.getValue(), a.getValue()));
        StringBuilder text = new StringBuilder("CPU (มี " + Runtime.getRuntime().availableProcessors() + " แกน)");
        for (int i = 0; i < sorted.size() && i < 6; i++)        // นาฬิกาของระบบเดิน 100 ครั้งต่อวินาที
            text.append('\n').append(sorted.get(i).getKey()).append("  ")
                    .append(Math.round(sorted.get(i).getValue() / seconds)).append('%');
        return text.toString();
    }

    private static String group(int pid, String comm, String cmdline) {
        if (pid == android.os.Process.myPid()) return "แอป Tabnux";
        String all = (comm + " " + cmdline).toLowerCase(java.util.Locale.ROOT);
        if (all.contains("xtigervnc") || all.contains("xvnc")) return "ตัวแสดงจอ (VNC)";
        if (all.contains("chrome")) return "Chrome";
        if (all.contains("pulseaudio")) return "ตัวเสียง";
        if (all.contains("wineserver")) return "wineserver";
        if (comm.contains("proot")) return "proot";
        return comm;
    }

    private static String read(String path) {
        try (BufferedReader r = new BufferedReader(new FileReader(path))) {
            String line = r.readLine();
            return line == null ? "" : line.replace('\0', ' ');
        } catch (Exception e) {
            return "";
        }
    }
}
