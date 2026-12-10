#include "voz.h"
#include <windows.h>
#include <sapi.h>

namespace ol {
typedef unsigned long (__stdcall *FnSpeak)(const wchar_t*);
typedef unsigned long (__stdcall *FnTest)();
typedef unsigned long (__stdcall *FnCancel)();
static HMODULE g_nvda; static FnSpeak g_speak; static FnTest g_test; static FnCancel g_cancel;
static ISpVoice* g_sapi;

void voz_iniciar() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g_nvda = LoadLibraryW(L"nvdaControllerClient64.dll");
    if (g_nvda) {
        g_speak = (FnSpeak)GetProcAddress(g_nvda, "nvdaController_speakText");
        g_test = (FnTest)GetProcAddress(g_nvda, "nvdaController_testIfRunning");
        g_cancel = (FnCancel)GetProcAddress(g_nvda, "nvdaController_cancelSpeech");
    }
    if (FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice, (void**)&g_sapi))) g_sapi = nullptr;
}

void decir(const std::wstring& t) {
    if (g_speak && g_test && g_test() == 0) { if (g_cancel) g_cancel(); if (g_speak(t.c_str()) == 0) return; }
    if (g_sapi) g_sapi->Speak(t.c_str(), SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr);
}
void voz_parar() { if (g_cancel && g_test && g_test() == 0) g_cancel(); if (g_sapi) g_sapi->Speak(L"", SPF_PURGEBEFORESPEAK, nullptr); }
void voz_cerrar() { if (g_sapi) { g_sapi->Release(); g_sapi = nullptr; } if (g_nvda) FreeLibrary(g_nvda); CoUninitialize(); }
}  // namespace ol
