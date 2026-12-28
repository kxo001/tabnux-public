/* โปรแกรมทดสอบเสียง ใช้ใน CI เท่านั้น */
#include <windows.h>
#include <mmsystem.h>
#include <math.h>
int main(void) {
    static short pcm[44100 * 2];
    WAVEFORMATEX f = {WAVE_FORMAT_PCM, 2, 44100, 44100 * 4, 4, 16, 0};
    HWAVEOUT out;
    for (int i = 0; i < 44100; i++) pcm[i * 2] = pcm[i * 2 + 1] = (short)(12000 * sin(i * 2 * 3.14159265 * 440 / 44100));
    if (waveOutOpen(&out, WAVE_MAPPER, &f, 0, 0, 0)) return 1;
    WAVEHDR h = {(LPSTR)pcm, sizeof pcm};
    waveOutPrepareHeader(out, &h, sizeof h);
    waveOutWrite(out, &h, sizeof h);
    Sleep(2000);
    return 0;
}
