// mp3towav <entree> <sortie.wav> : decode avec Media Foundation (Windows), passe en mono 16 bits a la frequence
// d'origine et normalise le pic a 90 %. Sert a preparer les sons du mode zombie.
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) return 2;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    MFStartup(MF_VERSION);
    IMFSourceReader* rd = nullptr;
    if (FAILED(MFCreateSourceReaderFromURL(argv[1], nullptr, &rd))) { fwprintf(stderr, L"ouverture impossible %s\n", argv[1]); return 1; }
    rd->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE);
    rd->SetStreamSelection(MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);
    IMFMediaType* want = nullptr;
    MFCreateMediaType(&want);
    want->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    want->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
    want->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
    if (FAILED(rd->SetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, want))) { fwprintf(stderr, L"pas de PCM\n"); return 1; }
    IMFMediaType* got = nullptr;
    rd->GetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, &got);
    const UINT32 rate = MFGetAttributeUINT32(got, MF_MT_AUDIO_SAMPLES_PER_SECOND, 44100);
    const UINT32 ch = std::max<UINT32>(1, MFGetAttributeUINT32(got, MF_MT_AUDIO_NUM_CHANNELS, 2));
    std::vector<float> mono;
    for (;;) {
        DWORD flags = 0;
        IMFSample* s = nullptr;
        if (FAILED(rd->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &flags, nullptr, &s))) break;
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
        if (!s) continue;
        IMFMediaBuffer* b = nullptr;
        s->ConvertToContiguousBuffer(&b);
        BYTE* p = nullptr;
        DWORD len = 0;
        b->Lock(&p, nullptr, &len);
        const int16_t* x = reinterpret_cast<const int16_t*>(p);
        const size_t frames = len / 2 / ch;
        for (size_t i = 0; i < frames; ++i) {
            float v = 0;
            for (UINT32 c = 0; c < ch; ++c) v += x[i * ch + c];
            mono.push_back(v / float(ch) / 32768.f);
        }
        b->Unlock();
        b->Release();
        s->Release();
    }
    float peak = 1e-6f;
    for (float v : mono) peak = std::max(peak, std::fabs(v));
    const float k = 0.9f / peak;
    FILE* f = _wfopen(argv[2], L"wb");
    if (!f) return 1;
    const DWORD data = DWORD(mono.size() * 2), riff = 36 + data, fmtLen = 16, byteRate = rate * 2;
    const WORD pcm = 1, one = 1, align = 2, bits = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmtLen, 4, 1, f);
    fwrite(&pcm, 2, 1, f); fwrite(&one, 2, 1, f); fwrite(&rate, 4, 1, f); fwrite(&byteRate, 4, 1, f);
    fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
    for (float v : mono) {
        const int16_t s = int16_t(std::lround(std::clamp(v * k, -1.f, 1.f) * 32767.f));
        fwrite(&s, 2, 1, f);
    }
    fclose(f);
    wprintf(L"%s : %.2f s, %u Hz, %u canaux -> mono\n", argv[2], double(mono.size()) / rate, rate, ch);
    return 0;
}
