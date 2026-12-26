// Prova con il driver installato: suona in un cavo, registra dall'altro capo.
// g++ -O2 -static -o prova_windows prove/prova_windows.cpp -lole32 -luuid
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <propsys.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>
static const PROPERTYKEY NOME = {{0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};
static int errori = 0;
static void ok(bool c, const std::string& t) { printf("%s %s\n", c ? "OK    " : "ERRORE", t.c_str()); fflush(stdout); errori += !c; }
static std::string n(double v) { char b[40]; snprintf(b, sizeof b, "%g", v); return b; }
static IMMDeviceEnumerator* en() { IMMDeviceEnumerator* e = nullptr; CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&e); return e; }
static IMMDevice* trova(EDataFlow v, const wchar_t* chi, bool stampa = false) {
    IMMDeviceEnumerator* e = en(); IMMDeviceCollection* c = nullptr; UINT q = 0; IMMDevice* r = nullptr;
    if (e && SUCCEEDED(e->EnumAudioEndpoints(v, DEVICE_STATE_ACTIVE, &c))) c->GetCount(&q);
    for (UINT i = 0; i < q; i++) { IMMDevice* d; IPropertyStore* p; PROPVARIANT s; PropVariantInit(&s); if (FAILED(c->Item(i, &d))) continue;
        if (SUCCEEDED(d->OpenPropertyStore(STGM_READ, &p))) { p->GetValue(NOME, &s); if (s.vt == VT_LPWSTR) { if (stampa) printf("  %s: %ls\n", v == eRender ? "uscita  " : "ingresso", s.pwszVal); if (!r && chi && wcsstr(s.pwszVal, chi)) { r = d; d->AddRef(); } } PropVariantClear(&s); p->Release(); } d->Release(); }
    if (c) c->Release(); if (e) e->Release(); return r; }
struct Flusso { IAudioClient* a = nullptr; IAudioRenderClient* r = nullptr; IAudioCaptureClient* c = nullptr; HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr); UINT32 tot = 0; int rate = 0, ch = 0; HRESULT hr = E_FAIL;
    Flusso(IMMDevice* d, bool usc) { WAVEFORMATEX* w = nullptr; if (!d) return; if (FAILED(hr = d->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)&a)) || FAILED(hr = a->GetMixFormat(&w))) return;
        rate = w->nSamplesPerSec; ch = w->nChannels; hr = a->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 1000000, 0, w, nullptr); CoTaskMemFree(w); if (FAILED(hr)) return;
        a->SetEventHandle(ev); a->GetBufferSize(&tot); hr = usc ? a->GetService(__uuidof(IAudioRenderClient), (void**)&r) : a->GetService(__uuidof(IAudioCaptureClient), (void**)&c); }
    ~Flusso() { if (a) a->Stop(); if (r) r->Release(); if (c) c->Release(); if (a) a->Release(); CloseHandle(ev); } };
static void suona(const wchar_t* cavo, double hz, float amp, std::atomic<bool>& stop, std::atomic<HRESULT>& esito) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); IMMDevice* d = trova(eRender, cavo); { Flusso f(d, true); esito = f.hr; unsigned long long k = 0;
        auto riempi = [&](UINT32 q) { BYTE* p; if (FAILED(f.r->GetBuffer(q, &p))) return; float* x = (float*)p; for (UINT32 i = 0; i < q; i++, k++) { double s = sin(2 * M_PI * hz * (double)(k % 48000) / 48000); x[2 * i] = (float)(amp * s); x[2 * i + 1] = (float)(amp * s / 2); } f.r->ReleaseBuffer(q, 0); };
        if (SUCCEEDED(f.hr)) { riempi(f.tot); f.a->Start(); while (!stop) { WaitForSingleObject(f.ev, 200); UINT32 u = 0; if (FAILED(f.a->GetCurrentPadding(&u))) { esito = E_ABORT; break; } if (f.tot > u) riempi(f.tot - u); } } }
    if (d) d->Release(); CoUninitialize(); }
static HRESULT registra(const wchar_t* cavo, double sec, std::vector<float>& y) {
    IMMDevice* d = trova(eCapture, cavo); HRESULT hr; { Flusso f(d, false); hr = f.hr; if (SUCCEEDED(hr)) { f.a->Start(); ULONGLONG fine = GetTickCount64() + (ULONGLONG)(sec * 1000);
        while (GetTickCount64() < fine) { WaitForSingleObject(f.ev, 200); UINT32 q; while (SUCCEEDED(f.c->GetNextPacketSize(&q)) && q) { BYTE* p; DWORD fl; if (FAILED(f.c->GetBuffer(&p, &q, &fl, nullptr, nullptr))) break; float* x = (float*)p; for (UINT32 i = 0; i < 2 * q; i++) y.push_back(fl & AUDCLNT_BUFFERFLAGS_SILENT ? 0 : x[i]); f.c->ReleaseBuffer(q); } } } }
    if (d) d->Release(); return hr; }
// Un seno rispetta x[n+1] = 2cos(w)x[n] - x[n-1]: dove non torna c'e' un buco o un salto.
static int strappi(const std::vector<float>& y, double hz, size_t da) { double k = 2 * cos(2 * M_PI * hz / 48000); int s = 0; for (size_t i = da + 1; i + 1 < y.size() / 2; i++) if (fabs(y[2 * i + 2] - k * y[2 * i] + y[2 * i - 2]) > 2e-3) { s++; i += 480; } return s; }
static float picco(const std::vector<float>& y, int l, size_t da) { float p = 0; for (size_t i = da; i < y.size() / 2; i++) p = std::max(p, fabsf(y[2 * i + l])); return p; }
int main(int argc, char** argv) {
    double sec = argc > 1 ? atof(argv[1]) : 30; CoInitializeEx(nullptr, COINIT_MULTITHREADED); printf("Dispositivi visti da Windows:\n"); trova(eRender, nullptr, true); trova(eCapture, nullptr, true);
    const wchar_t* cavi[] = {L"Cavo 1", L"Cavo 2"};
    for (auto c : cavi) { IMMDevice *a = trova(eRender, c), *b = trova(eCapture, c); char t[80]; snprintf(t, sizeof t, "%ls: uscita e ingresso presenti", c); ok(a && b, t); if (b) { Flusso g(b, false); char h[60]; snprintf(h, sizeof h, "  ingresso apribile (0x%08lX)", (unsigned long)g.hr); ok(SUCCEEDED(g.hr), h); } if (a) { Flusso f(a, true); ok(SUCCEEDED(f.hr) && f.rate == 48000 && f.ch == 2, "  48 kHz stereo (" + n(f.rate) + ", " + n(f.ch) + " canali)"); } }
    if (errori) return 1;
    for (int i = 0; i < 2; i++) { std::atomic<bool> stop{false}; std::atomic<HRESULT> e{S_OK}; double hz = i ? 440 : 1000; std::thread t(suona, cavi[i], hz, 0.5f, std::ref(stop), std::ref(e)); Sleep(500);
        std::vector<float> y, z; std::thread t2([&] { CoInitializeEx(nullptr, COINIT_MULTITHREADED); registra(cavi[1 - i], 5, z); CoUninitialize(); }); HRESULT hr = registra(cavi[i], sec, y); t2.join(); stop = true; t.join();
        std::string c = i ? "Cavo 2: " : "Cavo 1: "; ok(SUCCEEDED(hr) && SUCCEEDED(e.load()), c + "suona e registra insieme"); size_t da = 48000; float l = picco(y, 0, da), r = picco(y, 1, da); ok(fabsf(l - 0.5f) < 0.002 && fabsf(r - 0.25f) < 0.002, c + "livelli giusti, sinistra " + n(l) + ", destra " + n(r));
        int s = strappi(y, hz, da); ok(y.size() / 2 > (sec - 1) * 48000 && s == 0, c + n(y.size() / 96000.0) + " s registrati, strappi " + n(s)); ok(z.size() > 48000 && picco(z, 0, 0) == 0, c + "l'altro cavo resta muto"); }
    { std::vector<float> y; registra(L"Cavo 1", 2, y); ok(y.size() > 48000 && picco(y, 0, 0) == 0, "nessuno suona: silenzio"); }
    { std::atomic<bool> stop{false}; std::atomic<HRESULT> e{S_OK}; std::thread t(suona, L"Cavo 1", 1000.0, 0.5f, std::ref(stop), std::ref(e)); int male = 0; std::vector<std::thread> v;
      for (int k = 0; k < 4; k++) v.emplace_back([&, k] { CoInitializeEx(nullptr, COINIT_MULTITHREADED); for (int i = 0; i < 60; i++) { IMMDevice* d = trova(k & 1 ? eRender : eCapture, cavi[k / 2]); { Flusso f(d, k & 1); if (FAILED(f.hr)) male++; else { f.a->Start(); Sleep(5 + (i * 7) % 40); } } if (d) d->Release(); } CoUninitialize(); });
      for (auto& x : v) x.join(); std::vector<float> y; registra(L"Cavo 1", 4, y); stop = true; t.join(); ok(male == 0 && strappi(y, 1000, 48000) == 0, "240 aperture e chiusure insieme, poi ancora pulito (errori " + n(male) + ")"); }
    printf(errori ? "\n%d ERRORI\n" : "\nTutto a posto\n", errori); return errori != 0;
}
