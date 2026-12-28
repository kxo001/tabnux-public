package com.tabnux.app;

import java.io.BufferedInputStream;
import java.io.ByteArrayOutputStream;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

/** ตัวรับภาพแบบ VNC (RFB 3.8) ของ Tabnux: รองรับ Raw และ CopyRect */
final class RfbClient {
    interface Screen {
        void size(int width, int height);
        /** ภาพทั้งจอ เรียงไบต์ R,G,B,A ตรงกับ Bitmap ARGB_8888 */
        void present(byte[] frame);
        void frameDone();
    }

    private final DataInputStream in;
    private final OutputStream out;
    private final Screen screen;
    private int width, height;
    private byte[] frame = new byte[0];    // สำเนาจอ เขียนทับเฉพาะส่วนที่เปลี่ยน
    long busyNanos;                        // เวลาที่ใช้แปลงภาพ สำหรับวัดความเร็ว

    RfbClient(InputStream input, OutputStream output, Screen screen) {
        this.in = new DataInputStream(new BufferedInputStream(input, 1 << 16));
        this.out = output;
        this.screen = screen;
    }

    /** ทำงานจนการเชื่อมต่อปิด */
    void run() throws IOException {
        handshake();
        request(false);
        while (true) {
            int type = in.readUnsignedByte();
            if (type == 0) {
                update();
                long start = System.nanoTime();
                screen.present(frame);
                busyNanos += System.nanoTime() - start;
                screen.frameDone();
                request(true);
            } else if (type == 1) {          // ตารางสี (ไม่ใช้)
                in.readByte();
                in.readUnsignedShort();
                skip(in.readUnsignedShort() * 6);
            } else if (type == 3) {          // คลิปบอร์ด (ไม่ใช้)
                skip(3);
                skip(in.readInt());
            } else if (type != 2) {          // 2 = เสียงเตือน
                throw new IOException("ข้อความจากจอที่ไม่รู้จัก: " + type);
            }
        }
    }

    private void handshake() throws IOException {
        byte[] version = new byte[12];
        in.readFully(version);
        send("RFB 003.008\n".getBytes("US-ASCII"));
        int count = in.readUnsignedByte();
        if (count == 0) throw new IOException("จอปฏิเสธการเชื่อมต่อ");
        boolean none = false;
        for (int i = 0; i < count; i++) none |= in.readUnsignedByte() == 1;
        if (!none) throw new IOException("จอต้องการรหัสผ่าน");
        send(new byte[]{1});
        if (in.readInt() != 0) throw new IOException("เข้าจอไม่สำเร็จ");
        send(new byte[]{1});
        width = in.readUnsignedShort();
        height = in.readUnsignedShort();
        skip(16);
        skip(in.readInt());
        screen.size(width, height);
        frame = new byte[width * height * 4];

        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        DataOutputStream d = new DataOutputStream(bytes);
        // SetPixelFormat: 32 บิต little-endian, RGB
        d.writeByte(0); d.writeByte(0); d.writeShort(0);
        d.writeByte(32); d.writeByte(24); d.writeByte(0); d.writeByte(1);
        d.writeShort(255); d.writeShort(255); d.writeShort(255);
        d.writeByte(0); d.writeByte(8); d.writeByte(16);   // แดง เขียว น้ำเงิน
        d.writeByte(0); d.writeShort(0);
        // SetEncodings: CopyRect, Raw
        d.writeByte(2); d.writeByte(0); d.writeShort(2);
        d.writeInt(1); d.writeInt(0);
        send(bytes.toByteArray());
    }

    private void update() throws IOException {
        in.readByte();
        int rects = in.readUnsignedShort();
        for (int i = 0; i < rects; i++) {
            int x = in.readUnsignedShort(), y = in.readUnsignedShort();
            int w = in.readUnsignedShort(), h = in.readUnsignedShort();
            int encoding = in.readInt();
            if (x + w > width || y + h > height) throw new IOException("พื้นที่ภาพเกินจอ");
            if (encoding == 1) {
                copy(in.readUnsignedShort(), in.readUnsignedShort(), x, y, w, h);
            } else if (encoding == 0) {
                for (int row = 0; row < h; row++) {
                    int offset = ((y + row) * width + x) * 4;
                    in.readFully(frame, offset, w * 4);
                    for (int a = offset + 3, end = offset + w * 4; a < end; a += 4) frame[a] = -1;
                }
            } else {
                throw new IOException("รูปแบบภาพที่ไม่รองรับ: " + encoding);
            }
        }
    }

    private void copy(int srcX, int srcY, int x, int y, int w, int h) {
        for (int i = 0; i < h; i++) {
            int row = srcY < y ? h - 1 - i : i;          // ซ้อนกันได้ จึงเลือกทิศให้ไม่ทับต้นฉบับ
            System.arraycopy(frame, ((srcY + row) * width + srcX) * 4,
                    frame, ((y + row) * width + x) * 4, w * 4);
        }
    }

    private void request(boolean incremental) throws IOException {
        send(new byte[]{3, (byte) (incremental ? 1 : 0), 0, 0, 0, 0,
                (byte) (width >> 8), (byte) width, (byte) (height >> 8), (byte) height});
    }

    /** buttons: 1 = ซ้าย, 4 = ขวา */
    void pointer(int buttons, int x, int y) throws IOException {
        send(new byte[]{5, (byte) buttons, (byte) (x >> 8), (byte) x, (byte) (y >> 8), (byte) y});
    }

    /** keysym ของ X11 */
    void key(boolean down, int keysym) throws IOException {
        send(new byte[]{4, (byte) (down ? 1 : 0), 0, 0, (byte) (keysym >> 24),
                (byte) (keysym >> 16), (byte) (keysym >> 8), (byte) keysym});
    }

    private synchronized void send(byte[] data) throws IOException {
        out.write(data);
        out.flush();
    }

    private void skip(int n) throws IOException {
        in.readFully(new byte[n]);
    }
}
