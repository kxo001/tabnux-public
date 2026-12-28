package com.tabnux.app;

import android.app.Activity;
import android.app.ActivityManager;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.media.AudioFormat;
import android.media.AudioManager;
import android.media.AudioTrack;
import android.net.LocalSocket;
import android.net.LocalSocketAddress;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.Editable;
import android.text.InputType;
import android.text.Selection;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.Toast;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewConfiguration;
import android.view.WindowManager;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.util.concurrent.atomic.AtomicInteger;
import java.nio.ByteOrder;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** จอ Windows: เปิด X/VNC server และ Wine ใน Debian แล้วแสดงภาพ */
public class DisplayActivity extends Activity {
    private static final String START =
            "export DISPLAY=:1 WINEDEBUG=-all WINEDLLOVERRIDES='mscoree,mshtml,winemenubuilder.exe='\n"
            + "export BOX64_NOBANNER=1 BOX64_LOG=0 LIBGL_ALWAYS_SOFTWARE=1\n"
            // ภาษาไทย: ให้ Wine อ่านชื่อไฟล์ไทยถูกต้อง
            + "mkdir -p /usr/lib/locale && tar -xf /root/th_TH.tar -C /usr/lib/locale\n"
            + "export LC_CTYPE=th_TH.UTF-8 LC_MESSAGES=C.UTF-8\n"
            + "rm -rf /tmp/.X1-lock /tmp/.X11-unix /tmp/vnc.sock /tmp/closed\n"
            + ": > /tmp/type.txt\n"
            + "Xtigervnc :1 -geometry 960x640 -depth 24 -SecurityTypes None -rfbport -1"
            + " -FrameRate 30 -rfbunixpath /tmp/vnc.sock -nolisten tcp -nolisten local -extension MIT-SHM -extension DRI3 &\n"
            + "xpid=$!\n"
            + "for i in $(seq 1 60); do [ -S /tmp/vnc.sock ] && break; sleep 1; done\n"
            // เสียง: PulseAudio เขียนเสียงลงท่อ /tmp/audio.fifo ให้แอปอ่านไปเล่น
            + "[ -f /root/.audio-v1 ] || { tar -xf /root/audio.tar -C / && touch /root/.audio-v1; }\n"
            + "rm -f /tmp/audio.fifo /tmp/pulse.sock\n"
            + "export PULSE_SERVER=unix:/tmp/pulse.sock PULSE_RUNTIME_PATH=/tmp/pulse PULSE_STATE_PATH=/tmp/pulse-state\n"
            + "pulseaudio -n --daemonize=no --exit-idle-time=-1 --use-pid-file=no --disable-shm=yes"
            + " -L 'module-pipe-sink file=/tmp/audio.fifo format=s16le rate=48000 channels=2 use_system_clock_for_timing=yes'"
            + " -L 'module-native-protocol-unix socket=/tmp/pulse.sock auth-anonymous=1' > /root/pulse.log 2>&1 &\n"
            + "for i in $(seq 1 10); do [ -S /tmp/pulse.sock ] && break; sleep 1; done\n"
            + "export PULSE_LATENCY_MSEC=100\n"
            + "wineboot -i\n"
            + "c=/root/.wine/drive_c\n"
            + "if [ -d /root/Download ]; then ln -sfn /root/Download /root/.wine/dosdevices/d:; fi\n"
            + "cp /root/tabnux.bmp /root/tabtype.exe /root/tabdesk.exe /root/tabnux.reg $c/\n"
            // ฟอนต์ที่มีอักษรไทย ทั้งของ Windows เองและของ Chrome
            + "d=$(cat /root/winefonts.path)\n"
            + "cp /root/tahoma.ttf /root/tahomabd.ttf \"$d/\"\n"
            + "rm -f $c/windows/Fonts/leelawui.ttf\n"      // ฟอนต์ของรุ่น 0.8
            + "wine regedit 'C:\\tabnux.reg'\n"
            + "wineserver -k; sleep 1\n"          // เริ่ม Windows ใหม่ให้การปิดบริการมีผล
            + "desk='C:\\windows\\explorer.exe /desktop=Tabnux,960x640'\n";

    // แตก Chrome จาก MSI ครั้งแรก (ถ้าผู้ใช้กดทดสอบ Chrome)
    private static final String UNPACK_CHROME =
            "if [ ! -f $c/Chrome/chrome.exe ] && [ -f /root/chrome.msi ]; then\n"
            + "  if Z=/root/7z sh /root/unchrome.sh /root/chrome.msi $c/Chrome > /root/chrome.log 2>&1; then\n"
            + "    rm -f /root/chrome.msi\n"
            + "  fi\n"
            + "fi\n";

    private static final String DESKTOP =
            "wine $desk 'C:\\tabtype.exe' --setup\n"
            + "wine $desk 'C:\\tabtype.exe' 'Z:\\tmp\\type.txt' 'Z:\\tmp\\closed' &\n"
            + "wine $desk 'C:\\tabdesk.exe' &\n";

    private static final String OPEN_CHROME =
            "sleep 3\n"
            + "if [ -f $c/Chrome/chrome.exe ]; then\n"
            + "  wine $desk 'C:\\Chrome\\chrome.exe' --no-sandbox --disable-gpu --no-first-run --hide-crash-restore-bubble"
            + " --in-process-gpu --renderer-process-limit=1 --disable-extensions"
            + " --disable-background-networking --disable-component-update --disable-sync"
            + " --process-per-site --disable-site-isolation-trials --disable-breakpad --disable-features=IsolateOrigins,site-per-process,AudioServiceOutOfProcess,StorageServiceOutOfProcess --enable-features=NetworkServiceInProcess2"
            + " > /root/chrome-run.log 2>&1 &\n"
            + "else\n"
            + "  { echo 'Chrome unpack failed'; cat /root/chrome.log; } > $c/error.txt\n"
            + "  wine $desk notepad 'C:\\error.txt' &\n"
            + "fi\n";

    // รอจนผู้ใช้สั่ง Exit Desktop แล้วปิดทุกอย่าง
    private static final String WAIT =
            "while [ ! -f /tmp/closed ]; do sleep 1; done\n"
            + "wineserver -k\n"
            + "kill $xpid\n";

    private final ExecutorService input = Executors.newSingleThreadExecutor();
    private ScreenView view;
    private Typing typing;
    private Process session;
    private LocalSocket socket;
    private volatile RfbClient client;
    private volatile boolean closed;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        setVolumeControlStream(AudioManager.STREAM_MUSIC);      // ปุ่มเพิ่ม/ลดเสียงคุมเสียง Windows
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON
                | WindowManager.LayoutParams.FLAG_FULLSCREEN);
        view = new ScreenView();
        LinearLayout root = new LinearLayout(this);
        root.setBackgroundColor(Color.BLACK);
        root.addView(view, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.MATCH_PARENT, 1));
        LinearLayout bar = new LinearLayout(this);
        bar.setOrientation(LinearLayout.VERTICAL);
        bar.setGravity(Gravity.CENTER);
        button(bar, "⌨\nพิมพ์", v -> {
            view.requestFocus();
            InputMethodManager m = (InputMethodManager) getSystemService(INPUT_METHOD_SERVICE);
            m.showSoftInput(view, InputMethodManager.SHOW_FORCED);
        });
        button(bar, "คลิก\nขวา", v -> {
            view.rightNext = true;
            Toast.makeText(this, "แตะตำแหน่งที่ต้องการคลิกขวา", Toast.LENGTH_SHORT).show();
        });
        button(bar, "คัดลอก", v -> combo(true, false, false, 'C'));
        button(bar, "วาง", v -> combo(true, false, false, 'V'));
        button(bar, "วัด\nความเร็ว", v -> toggleMeter());
        button(bar, "✕\nปิด", v -> line("a115"));      // Alt+F4
        root.addView(bar, new LinearLayout.LayoutParams(Math.round(72 * getResources().getDisplayMetrics().density),
                LinearLayout.LayoutParams.MATCH_PARENT));
        setContentView(root);
        view.message("กำลังเปิด Windows ครั้งแรกอาจนานหลายนาที...");
        new Thread(this::connect).start();
        watchMemory();
    }

    private final AtomicInteger frames = new AtomicInteger();
    private volatile Meter meter;
    private volatile String meterText = "";

    private void toggleMeter() {
        if (meter != null) {
            meter = null;
            view.invalidate();
            return;
        }
        Meter m = new Meter();
        meter = m;
        meterText = "กำลังวัด...";
        view.invalidate();
        new Thread(() -> {
            long lastBusy = client == null ? 0 : client.busyNanos;
            m.sample();
            frames.set(0);
            while (!closed && meter == m) {
                try {
                    Thread.sleep(3000);
                } catch (InterruptedException e) {
                    return;
                }
                long busy = client == null ? 0 : client.busyNanos;
                int count = frames.getAndSet(0);
                meterText = "ภาพ " + Math.round(count / 3f) + " เฟรม/วินาที\n"
                        + "แปลงภาพ " + (count == 0 ? 0 : (busy - lastBusy) / count / 1000000f) + " ms/เฟรม\n"
                        + m.sample();
                lastBusy = busy;
                view.postInvalidate();
            }
        }).start();
    }

    private void button(LinearLayout bar, String label, View.OnClickListener action) {
        Button b = new Button(this);
        b.setText(label);
        b.setTextSize(14);
        b.setFocusable(false);
        b.setOnClickListener(action);
        bar.addView(b, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT));
    }

    // จด RAM ว่างต่ำสุดไว้ ใช้หาสาเหตุเวลาแอปถูกปิด
    private volatile int peakProcesses;
    private boolean lowSpaceTold;

    private void watchMemory() {
        ActivityManager am = (ActivityManager) getSystemService(ACTIVITY_SERVICE);
        new Thread(() -> {
            long low = Long.MAX_VALUE;
            while (!closed) {
                ActivityManager.MemoryInfo info = new ActivityManager.MemoryInfo();
                am.getMemoryInfo(info);
                // เตือนระหว่างใช้ Windows เมื่อพื้นที่ใกล้เต็ม (เช่น กำลังดาวน์โหลดไฟล์ใหญ่)
                long space = new android.os.StatFs(getFilesDir().getPath()).getAvailableBytes();
                if (space < 1536L << 20 && !lowSpaceTold) {
                    lowSpaceTold = true;
                    runOnUiThread(() -> Toast.makeText(this, "⚠️ พื้นที่ใกล้เต็ม เหลือ " + (space >> 20)
                            + " MB ฝากไฟล์ขึ้นคลาวด์ได้ที่หน้าแรกของ Tabnux", Toast.LENGTH_LONG).show());
                } else if (space > 2048L << 20) {
                    lowSpaceTold = false;
                }
                String[] entries = new File("/proc").list();       // เห็นเฉพาะโปรเซสของแอปเอง
                if (entries != null) {
                    int count = 0;
                    for (String entry : entries) if (entry.matches("[0-9]+")) count++;
                    peakProcesses = Math.max(peakProcesses, count);
                }
                if (info.availMem < low) {
                    low = info.availMem;
                    try (OutputStream os = new FileOutputStream(new File(getFilesDir(), "mem.txt"))) {
                        os.write(((low >> 20) + " / " + (info.totalMem >> 20) + " MB").getBytes("UTF-8"));
                    } catch (Exception ignored) {
                        // จดไม่ได้ก็ไม่เป็นไร
                    }
                }
                try {
                    Thread.sleep(1000);
                } catch (InterruptedException e) {
                    return;
                }
            }
        }).start();
    }

    // อ่านเสียงจาก PulseAudio ในระบบ แล้วเล่นออกลำโพง
    private void playAudio(Linux linux) {
        File fifo = new File(linux.rootfs, "tmp/audio.fifo");
        new Thread(() -> {
            for (int i = 0; i < 60 && !fifo.exists() && !closed; i++) {
                try {
                    Thread.sleep(500);
                } catch (InterruptedException e) {
                    return;
                }
            }
            if (closed || !fifo.exists()) return;       // ไม่มีเสียง แต่จอยังใช้ได้
            android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_URGENT_AUDIO);
            int min = AudioTrack.getMinBufferSize(48000, AudioFormat.CHANNEL_OUT_STEREO,
                    AudioFormat.ENCODING_PCM_16BIT);
            int size = Math.max(min * 2, 48000 * 4 * 3 / 5);    // ที่พักเสียง 0.6 วินาที
            AudioTrack track = new AudioTrack(AudioManager.STREAM_MUSIC, 48000, AudioFormat.CHANNEL_OUT_STEREO,
                    AudioFormat.ENCODING_PCM_16BIT, size, AudioTrack.MODE_STREAM);
            try (InputStream in = new java.io.FileInputStream(fifo)) {
                byte[] buf = new byte[4096];
                int have = 0, held = 0, underruns = 0;
                boolean playing = false;
                for (int n; !closed && (n = in.read(buf, have, buf.length - have)) > 0; ) {
                    have += n;
                    int whole = have - have % 4;        // ส่งทีละเฟรมเต็ม (ซ้าย+ขวา)
                    track.write(buf, 0, whole);
                    System.arraycopy(buf, whole, buf, 0, have - whole);
                    have -= whole;
                    if (!playing) {                     // สะสมเสียงให้พอก่อนเริ่มเล่น
                        held += whole;
                        if (held >= size * 3 / 4) {
                            track.play();
                            playing = true;
                        }
                    } else if (track.getUnderrunCount() > underruns) {  // เสียงขาดตอน หยุดสะสมใหม่
                        underruns = track.getUnderrunCount();
                        track.pause();
                        playing = false;
                        held = 0;
                    }
                }
                if (!closed && !exitedByUser(linux)) {
                    runOnUiThread(() -> Toast.makeText(this, "ตัวเสียงหยุดทำงาน",
                            Toast.LENGTH_LONG).show());
                }
            } catch (Exception ignored) {
                // ปิดระบบแล้ว
            }
            track.release();
        }).start();
    }

    private void connect() {
        Linux linux = new Linux(this);
        try {
            linux.prepare(this);
            File path = new File(linux.rootfs, "tmp/vnc.sock");
            path.delete();
            new File(linux.rootfs, "tmp/audio.fifo").delete();   // ท่อของรอบก่อน เปิดแล้วจะไม่มีเสียง
            synchronized (this) {
                if (closed) return;
                boolean chrome = getIntent().getBooleanExtra("chrome", false);
                prepareFiles(linux);
                String script = START + (chrome ? UNPACK_CHROME : "") + DESKTOP
                        + (chrome ? OPEN_CHROME : "") + WAIT;
                session = linux.shell(script).redirectOutput(linux.log).start();
            }
            for (int i = 0; i < 120 && !path.exists() && !closed; i++) Thread.sleep(500);
            open(path);
            playAudio(linux);
            int drops = 0;
            while (true) {
                long since = System.currentTimeMillis();
                try {
                    client = new RfbClient(socket.getInputStream(), socket.getOutputStream(), view);
                    client.run();
                } catch (java.io.IOException e) {
                    // จอหลุด: ต่อใหม่เอง ยกเว้นผู้ใช้ปิด หรือหลุดรัว ๆ จนต่อไม่ติด
                    if (closed || exitedByUser(linux)) throw e;
                    if (System.currentTimeMillis() - since > 30000) drops = 0;
                    if (++drops > 5) throw new Exception("จอหลุด: " + e);
                    socket.close();
                    Thread.sleep(1000);
                    open(path);
                }
            }
        } catch (Exception e) {
            if (closed) return;
            if (exitedByUser(linux)) runOnUiThread(this::finish);
            else view.message("❌ " + e.getMessage() + "\n" + diagnose(linux) + "\n\n" + linux.tail());
        }
    }

    // สรุปสาเหตุที่น่าจะเป็น ตอนจอหยุดทำงาน
    private String diagnose(Linux linux) {
        return "RAM ว่างต่ำสุด: " + read(new File(getFilesDir(), "mem.txt")) + "\nโปรเซสสูงสุด: " + peakProcesses;
    }

    private static String read(File f) {
        try (java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(f))) {
            String line = r.readLine();
            return line == null ? "" : line.trim();
        } catch (Exception e) {
            return "";
        }
    }

    private void open(File path) throws Exception {
        Exception last = null;
        for (int i = 0; i < 20 && !closed; i++) {
            try {
                LocalSocket s = new LocalSocket();
                s.connect(new LocalSocketAddress(path.getPath(), LocalSocketAddress.Namespace.FILESYSTEM));
                socket = s;
                return;
            } catch (Exception e) {
                last = e;
                Thread.sleep(500);
            }
        }
        throw new Exception("ต่อจอไม่ได้: " + last);
    }

    private boolean exitedByUser(Linux linux) {
        return new File(linux.rootfs, "tmp/closed").exists();
    }

    /** ใส่ตัวช่วยพิมพ์ ตัวแตก Chrome และภาพพื้นหลังลงในระบบ */
    private void prepareFiles(Linux linux) throws Exception {
        File root = new File(linux.rootfs, "root");
        for (String name : new String[]{"tabtype.exe", "tabdesk.exe", "7z", "7z.so", "unchrome.sh",
                "tahoma.ttf", "tahomabd.ttf", "winefonts.path", "th_TH.tar", "audio.tar"}) {
            try (InputStream in = getAssets().open(name);
                 OutputStream os = new FileOutputStream(new File(root, name))) {
                byte[] buf = new byte[65536];
                for (int n; (n = in.read(buf)) > 0; ) os.write(buf, 0, n);
            }
        }
        if (!new File(root, "7z").setExecutable(true)) throw new Exception("ตั้งสิทธิ์ 7z ไม่ได้");
        writeWallpaper(new File(root, "tabnux.bmp"));
        try (OutputStream os = new FileOutputStream(new File(root, "tabnux.reg"))) {
            os.write(REG.getBytes("US-ASCII"));
        }
    }

    // ตัวหนังสือเรียบ และให้ Notepad ใช้ฟอนต์ที่มีภาษาไทย
    private static final String REG = "REGEDIT4\r\n\r\n"
            + "[HKEY_CURRENT_USER\\Control Panel\\Desktop]\r\n"
            + "\"FontSmoothing\"=\"2\"\r\n"
            + "\"FontSmoothingType\"=dword:00000002\r\n"
            + "\"FontSmoothingGamma\"=dword:00000578\r\n"
            + "\"FontSmoothingOrientation\"=dword:00000001\r\n\r\n"
            + "[HKEY_CURRENT_USER\\Software\\Microsoft\\Notepad]\r\n"
            + "\"lfFaceName\"=\"Tahoma\"\r\n"
            + "\"iPointSize\"=dword:0000008c\r\n"
            // บริการที่ไม่ได้ใช้บนแท็บเล็ต ปิดเพื่อลดจำนวนโปรเซส
            + "\r\n[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\PlugPlay]\r\n\"Start\"=dword:00000004\r\n"
            + "\r\n[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\winebus]\r\n\"Start\"=dword:00000004\r\n"
            + "\r\n[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\wineusb]\r\n\"Start\"=dword:00000004\r\n"
            + "\r\n[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Spooler]\r\n\"Start\"=dword:00000004\r\n";

    // ภาพพื้นหลังไล่สี เป็น BMP 24 บิต
    private static void writeWallpaper(File file) throws Exception {
        int w = 960, h = 640;
        ByteBuffer head = ByteBuffer.allocate(54).order(ByteOrder.LITTLE_ENDIAN);
        head.put((byte) 'B').put((byte) 'M').putInt(54 + w * h * 3).putInt(0).putInt(54)
                .putInt(40).putInt(w).putInt(h).putShort((short) 1).putShort((short) 24)
                .putInt(0).putInt(w * h * 3).putInt(2835).putInt(2835).putInt(0).putInt(0);
        try (OutputStream os = new FileOutputStream(file)) {
            os.write(head.array());
            byte[] row = new byte[w * 3];
            for (int y = 0; y < h; y++) {          // แถวแรกใน BMP คือล่างสุด
                for (int x = 0; x < w; x++) {
                    row[x * 3] = (byte) (120 + 80 * y / h);
                    row[x * 3 + 1] = (byte) (60 + 50 * y / h);
                    row[x * 3 + 2] = (byte) (20 + 20 * y / h);
                }
                os.write(row);
            }
        }
    }

    private void send(int buttons, int x, int y) {
        input.execute(() -> {
            try {
                if (client != null) client.pointer(buttons, x, y);
            } catch (Exception ignored) {
                // การเชื่อมต่อปิดแล้ว ตัวรับภาพจะแจ้งเอง
            }
        });
    }

    private void line(String text) {
        input.execute(() -> {
            File queue = new File(getFilesDir(), "rootfs/tmp/type.txt");
            try (OutputStream os = new FileOutputStream(queue, true)) {
                os.write((text + "\n").getBytes("US-ASCII"));
            } catch (Exception ignored) {
                // ยังไม่พร้อมรับการพิมพ์
            }
        });
    }

    /** รหัสปุ่มของ Windows */
    private void key(int vk) {
        line("k" + vk);
    }

    private void type(CharSequence text) {
        text.codePoints().forEach(c -> {
            if (c == '\n') key(13);
            else line(Integer.toString(c));
        });
    }

    private static int special(int code) {
        switch (code) {
            case KeyEvent.KEYCODE_DEL: return 8;
            case KeyEvent.KEYCODE_FORWARD_DEL: return 46;
            case KeyEvent.KEYCODE_ENTER: return 13;
            case KeyEvent.KEYCODE_TAB: return 9;
            case KeyEvent.KEYCODE_ESCAPE: return 27;
            case KeyEvent.KEYCODE_DPAD_LEFT: return 37;
            case KeyEvent.KEYCODE_DPAD_UP: return 38;
            case KeyEvent.KEYCODE_DPAD_RIGHT: return 39;
            case KeyEvent.KEYCODE_DPAD_DOWN: return 40;
            default: return 0;
        }
    }

    private static int shortcutKey(int code) {
        if (code >= KeyEvent.KEYCODE_A && code <= KeyEvent.KEYCODE_Z) return 'A' + code - KeyEvent.KEYCODE_A;
        if (code >= KeyEvent.KEYCODE_0 && code <= KeyEvent.KEYCODE_9) return '0' + code - KeyEvent.KEYCODE_0;
        if (code >= KeyEvent.KEYCODE_F1 && code <= KeyEvent.KEYCODE_F12) return 112 + code - KeyEvent.KEYCODE_F1;
        return 0;
    }

    /** กดปุ่มร่วมกับ Ctrl / Shift / Alt ใน Windows */
    private void combo(boolean ctrl, boolean shift, boolean alt, int vk) {
        if (ctrl) line("d17");
        if (shift) line("d16");
        if (alt) line("d18");
        key(vk);
        if (alt) line("u18");
        if (shift) line("u16");
        if (ctrl) line("u17");
        if (typing != null) typing.forget();
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent e) {
        int vk = special(e.getKeyCode());
        if (e.isCtrlPressed() || e.isAltPressed() && !e.isShiftPressed()) {   // คำสั่งลัดจากคีย์บอร์ดจริง
            int code = vk != 0 ? vk : shortcutKey(e.getKeyCode());
            // AltGr หรือปุ่มระบบของ Android ปล่อยผ่าน
            if (code != 0 && (e.isCtrlPressed() || code == 115)) {
                if (e.getAction() == KeyEvent.ACTION_DOWN) combo(e.isCtrlPressed(), e.isShiftPressed(), e.isAltPressed(), code);
                return true;
            }
        }
        int c = e.getUnicodeChar();
        if (vk == 0 && c <= 0) return super.dispatchKeyEvent(e);
        if (e.getAction() == KeyEvent.ACTION_DOWN) {
            if (vk != 0) key(vk);
            else line(Integer.toString(c));
            if (typing != null) typing.pressed(vk, c);
        }
        return true;
    }

    /**
     * รับข้อความจากคีย์บอร์ดบนจอ เก็บข้อความที่พิมพ์ไว้จริง เพราะคีย์บอร์ดภาษาไทย
     * ต้องเห็นตัวอักษรก่อนหน้า จึงจะยอมใส่สระบน/ล่างและวรรณยุกต์
     */
    private class Typing extends BaseInputConnection {
        private String sent = "";   // ข้อความที่ส่งเข้า Windows แล้ว

        Typing(View v) {
            super(v, true);
        }

        private void sync() {
            Editable text = getEditable();
            String now = text.toString();
            int same = 0;
            while (same < sent.length() && same < now.length() && sent.charAt(same) == now.charAt(same)) same++;
            if (same > 0 && Character.isHighSurrogate(now.charAt(same - 1))) same--;
            for (int i = sent.codePointCount(same, sent.length()); i > 0; i--) key(8);
            type(now.substring(same));
            sent = now;
            if (sent.length() > 400) {          // ตัดข้อความเก่าทิ้ง
                sent = sent.substring(200);
                text.delete(0, 200);
            }
            notifyKeyboard();
        }

        private void notifyKeyboard() {
            Editable text = getEditable();
            InputMethodManager m = (InputMethodManager) getSystemService(INPUT_METHOD_SERVICE);
            m.updateSelection(view, Selection.getSelectionStart(text), Selection.getSelectionEnd(text),
                    getComposingSpanStart(text), getComposingSpanEnd(text));
        }

        /** เมื่อย้ายตำแหน่งพิมพ์ใน Windows ข้อความเดิมใช้อ้างอิงไม่ได้แล้ว */
        void forget() {
            removeComposingSpans(getEditable());
            getEditable().clear();
            sent = "";
            notifyKeyboard();
        }

        /** ปุ่มที่คีย์บอร์ดส่งมาเป็นปุ่มกด ให้ข้อความที่เก็บไว้ตรงกับใน Windows */
        void pressed(int vk, int c) {
            Editable text = getEditable();
            if (vk == 8) {
                if (text.length() > 0) text.delete(text.length() - 1, text.length());
            } else if (vk != 0) {
                forget();
                return;
            } else {
                text.append(new String(Character.toChars(c)));
                Selection.setSelection(text, text.length());
            }
            sent = text.toString();
            notifyKeyboard();
        }

        @Override
        public boolean setComposingText(CharSequence text, int cursor) {
            super.setComposingText(text, cursor);
            sync();
            return true;
        }

        @Override
        public boolean commitText(CharSequence text, int cursor) {
            super.commitText(text, cursor);
            sync();
            return true;
        }

        @Override
        public boolean deleteSurroundingText(int before, int after) {
            // ลบเกินข้อความที่เก็บไว้ ต้องส่งปุ่มลบไปเอง
            int cursor = Math.max(0, Selection.getSelectionStart(getEditable()));
            for (int i = cursor; i < before; i++) key(8);
            super.deleteSurroundingText(before, after);
            sync();
            return true;
        }

        @Override
        public boolean deleteSurroundingTextInCodePoints(int before, int after) {
            return deleteSurroundingText(before, after);
        }
    }

    @Override
    protected void onDestroy() {
        synchronized (this) {
            closed = true;
            if (session != null) session.destroy();
        }
        try {
            if (socket != null) socket.close();
        } catch (Exception ignored) {
            // ปิดอยู่แล้ว
        }
        input.shutdown();
        super.onDestroy();
    }

    /** แตะ = คลิกซ้าย, กดค้าง = คลิกขวา, ลาก = ลากเมาส์, สองนิ้ว = เลื่อนหน้า */
    private class ScreenView extends View implements RfbClient.Screen {
        private final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG | Paint.ANTI_ALIAS_FLAG);
        private final Handler handler = new Handler(Looper.getMainLooper());
        private final RectF area = new RectF();
        private final int slop = ViewConfiguration.get(DisplayActivity.this).getScaledTouchSlop();
        private Bitmap bitmap;
        private boolean hasFrame;
        private String text = "";
        private float downX, downY;
        private boolean dragging, rightClicked, scrolling;
        private float scrollY, tapX, tapY;
        private long tapTime;
        boolean rightNext;
        private final Runnable longPress = () -> {
            rightClicked = true;
            send(4, fbX(downX), fbY(downY));          // คลิกขวา ให้ Windows แสดงเมนูเอง
            send(0, fbX(downX), fbY(downY));
        };

        ScreenView() {
            super(DisplayActivity.this);
            setFocusable(true);
            setFocusableInTouchMode(true);
        }

        @Override
        public boolean onCheckIsTextEditor() {
            return true;
        }

        @Override
        public InputConnection onCreateInputConnection(EditorInfo info) {
            info.inputType = InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS;
            info.imeOptions = EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_ACTION_NONE;
            info.initialSelStart = 0;
            info.initialSelEnd = 0;
            typing = new Typing(this);
            return typing;
        }

        void message(String m) {
            post(() -> {
                text = m;
                hasFrame = false;
                invalidate();
            });
        }

        @Override
        public synchronized void size(int w, int h) {
            bitmap = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
        }

        @Override
        public synchronized void present(byte[] frame) {
            bitmap.copyPixelsFromBuffer(ByteBuffer.wrap(frame));
        }

        @Override
        public void frameDone() {
            hasFrame = true;
            frames.incrementAndGet();
            postInvalidate();
        }

        @Override
        protected synchronized void onDraw(Canvas canvas) {
            canvas.drawColor(Color.BLACK);
            if (bitmap != null) {
                float scale = Math.min(getWidth() / (float) bitmap.getWidth(),
                        getHeight() / (float) bitmap.getHeight());
                float w = bitmap.getWidth() * scale, h = bitmap.getHeight() * scale;
                area.set((getWidth() - w) / 2, (getHeight() - h) / 2,
                        (getWidth() + w) / 2, (getHeight() + h) / 2);
                canvas.drawBitmap(bitmap, null, area, paint);
            }
            if (!hasFrame || isBlank()) {
                if (text.startsWith("❌")) canvas.drawColor(0xE6000000);
                paint.setColor(Color.WHITE);
                paint.setTextSize(32);
                float y = 60;
                for (String line : text.split("\n")) {
                    canvas.drawText(line, 40, y, paint);
                    y += 42;
                }
            }
            if (meter != null) {
                paint.setTextSize(30);
                String[] lines = meterText.split("\n");
                paint.setColor(0xC0000000);
                canvas.drawRect(getWidth() - 520, 0, getWidth(), 20 + 38 * lines.length, paint);
                paint.setColor(Color.GREEN);
                for (int i = 0; i < lines.length; i++) canvas.drawText(lines[i], getWidth() - 500, 40 + 38 * i, paint);
                paint.setColor(Color.WHITE);
            }
        }

        // จอ X ยังดำอยู่ระหว่างรอ Windows จึงแสดงข้อความต่อ
        private boolean isBlank() {
            return bitmap == null
                    || (bitmap.getPixel(bitmap.getWidth() / 2, bitmap.getHeight() / 2) == Color.BLACK
                    && bitmap.getPixel(2, bitmap.getHeight() - 3) == Color.BLACK);
        }

        private int fbX(float x) {
            int max = bitmap == null ? 0 : bitmap.getWidth() - 1;
            return Math.max(0, Math.min(max, Math.round((x - area.left) / area.width() * (max + 1))));
        }

        private int fbY(float y) {
            int max = bitmap == null ? 0 : bitmap.getHeight() - 1;
            return Math.max(0, Math.min(max, Math.round((y - area.top) / area.height() * (max + 1))));
        }

        @Override
        public boolean onHoverEvent(MotionEvent e) {      // ปากกา S Pen ลอยเหนือจอ = เลื่อนเมาส์
            if (bitmap != null && !area.isEmpty()) send(0, fbX(e.getX()), fbY(e.getY()));
            return true;
        }

        @Override
        public boolean onTouchEvent(MotionEvent e) {
            if (bitmap == null || area.isEmpty()) return true;
            float x = e.getX(), y = e.getY();
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    // แตะครั้งที่สองใกล้ที่เดิม ให้ลงจุดเดียวกันเป๊ะ Windows จะนับเป็นดับเบิลคลิก
                    if (e.getEventTime() - tapTime < 500 && Math.hypot(x - tapX, y - tapY) < slop * 5) {
                        x = tapX;
                        y = tapY;
                    }
                    downX = x;
                    downY = y;
                    scrolling = false;
                    dragging = false;
                    rightClicked = false;
                    send(0, fbX(x), fbY(y));
                    handler.postDelayed(longPress, rightNext ? 0 : ViewConfiguration.getLongPressTimeout());
                    rightNext = false;
                    break;
                case MotionEvent.ACTION_POINTER_DOWN:       // นิ้วที่สอง = เลื่อนหน้า
                    handler.removeCallbacks(longPress);
                    if (dragging) send(0, fbX(x), fbY(y));
                    dragging = false;
                    scrolling = true;
                    scrollY = y;
                    break;
                case MotionEvent.ACTION_MOVE:
                    if (scrolling) {
                        float step = slop * 3;
                        while (Math.abs(y - scrollY) >= step) {
                            boolean up = y > scrollY;       // ลากนิ้วลง = เลื่อนขึ้น
                            send(up ? 8 : 16, fbX(x), fbY(y));
                            send(0, fbX(x), fbY(y));
                            scrollY += up ? step : -step;
                        }
                    } else if (!dragging && !rightClicked && Math.hypot(x - downX, y - downY) > slop) {
                        handler.removeCallbacks(longPress);
                        dragging = true;
                        send(1, fbX(downX), fbY(downY));
                    }
                    if (dragging) send(1, fbX(x), fbY(y));
                    break;
                case MotionEvent.ACTION_UP:
                    handler.removeCallbacks(longPress);
                    if (dragging) send(0, fbX(x), fbY(y));
                    else if (!rightClicked && !scrolling) {
                        send(1, fbX(downX), fbY(downY));
                        send(0, fbX(downX), fbY(downY));
                        tapX = downX;
                        tapY = downY;
                        tapTime = e.getEventTime();
                    }
                    if (!scrolling && typing != null) typing.forget();
                    break;
                case MotionEvent.ACTION_CANCEL:
                    handler.removeCallbacks(longPress);
                    if (dragging) send(0, fbX(x), fbY(y));
                    break;
                default:
                    break;
            }
            return true;
        }
    }
}
