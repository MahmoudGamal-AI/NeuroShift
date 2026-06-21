#include <windows.h>
#include <shellapi.h>
#include "dict_data.h"

#define MAX_BUFFER 128

struct KeyRecord {
    USHORT vkey;
    bool shifted;
};
KeyRecord g_wordBuffer[MAX_BUFFER];
int g_wordLength = 0;
bool g_isWordValid = true;

HWND g_activeWindow = NULL;
bool g_isShiftPressed = false;
bool g_isCapsPressed = false;
bool g_isEnabled = true;

UINT g_msgTaskbarCreated = 0;
#define WM_TRAYICON (WM_APP + 1)
#define IDM_TOGGLE 1001
#define IDM_EXIT 1002
NOTIFYICONDATAW g_nid = {};

// Convert Virtual Key to English Character
wchar_t VKeyToEnChar(USHORT vkey, bool shifted) {
    if (vkey >= 'A' && vkey <= 'Z') return shifted ? vkey : (vkey + 32);
    if (vkey >= '0' && vkey <= '9') {
        if (!shifted) return vkey;
        const wchar_t shiftNums[] = L")!@#$%^&*(";
        return shiftNums[vkey - '0'];
    }
    if (vkey == VK_SPACE) return L' ';
    switch (vkey) {
        case VK_OEM_1: return shifted ? L':' : L';';
        case VK_OEM_2: return shifted ? L'?' : L'/';
        case VK_OEM_3: return shifted ? L'~' : L'`';
        case VK_OEM_4: return shifted ? L'{' : L'[';
        case VK_OEM_5: return shifted ? L'|' : L'\\';
        case VK_OEM_6: return shifted ? L'}' : L']';
        case VK_OEM_7: return shifted ? L'"' : L'\'';
        case VK_OEM_COMMA: return shifted ? L'<' : L',';
        case VK_OEM_PERIOD: return shifted ? L'>' : L'.';
        case VK_OEM_MINUS: return shifted ? L'_' : L'-';
        case VK_OEM_PLUS: return shifted ? L'+' : L'=';
    }
    return 0;
}

wchar_t MapEnToAr(wchar_t enChar) {
    switch (enChar) {
        case L'q': return L'ض'; case L'w': return L'ص'; case L'e': return L'ث';
        case L'r': return L'ق'; case L't': return L'ف'; case L'y': return L'غ';
        case L'u': return L'ع'; case L'i': return L'ه'; case L'o': return L'خ';
        case L'p': return L'ح'; case L'[': return L'ج'; case L']': return L'د';
        case L'a': return L'ش'; case L's': return L'س'; case L'd': return L'ي';
        case L'f': return L'ب'; case L'g': return L'ل'; case L'h': return L'ا';
        case L'j': return L'ت'; case L'k': return L'ن'; case L'l': return L'م';
        case L';': return L'ك'; case L'\'': return L'ط'; case L'z': return L'ئ';
        case L'x': return L'ء'; case L'c': return L'ؤ'; case L'v': return L'ر';
        case L'b': return L'ل'; case L'n': return L'ى'; case L'm': return L'ة';
        case L',': return L'و'; case L'.': return L'ز'; case L'/': return L'ظ';
        case L'~': return L'ذ'; case L' ': return L' ';
    }
    return enChar;
}

int CharToIndex(wchar_t c) {
    if (c >= L'a' && c <= L'z') return c - L'a' + 1;
    if (c >= 0x0621 && c <= 0x064A) return c - 0x0621 + 27;
    if (c == L' ') return 0;
    return 63;
}

bool CheckBloom(const uint8_t* bloom, const wchar_t* word, int length) {
    if (length < 2) return false;
    uint32_t h1 = 2166136261U;
    for (int i=0; i<length; i++) {
        h1 ^= (uint32_t)word[i];
        h1 *= 16777619U;
    }
    uint32_t h2 = 5381U;
    for (int i=0; i<length; i++) {
        h2 = ((h2 << 5) + h2 + (uint32_t)word[i]);
    }
    for (int i=0; i<3; i++) {
        uint32_t idx = (h1 + i * h2) % 524288;
        if (!(bloom[idx / 8] & (1 << (idx % 8)))) return false;
    }
    return true;
}

bool IsFullscreen(HWND hwnd) {
    return false; // Removed because Maximized windows trigger it incorrectly.
}

INPUT g_swapInputs[300];

void SwapAndRetype(const wchar_t* correctString, int length, USHORT triggerVkey, bool toArabic) {
    HKL hkls[16];
    int count = GetKeyboardLayoutList(16, hkls);
    HKL targetHkl = 0;
    for (int i=0; i<count; i++) {
        if (toArabic && PRIMARYLANGID(LOWORD(hkls[i])) == LANG_ARABIC) targetHkl = hkls[i];
        if (!toArabic && PRIMARYLANGID(LOWORD(hkls[i])) == LANG_ENGLISH) targetHkl = hkls[i];
    }
    
    if (targetHkl != 0) {
        HWND hwnd = GetForegroundWindow();
        PostMessage(hwnd, WM_INPUTLANGCHANGEREQUEST, 0, (LPARAM)targetHkl);
    }
    
    int backspaces = length + (triggerVkey == 0 ? 0 : 1);
    
    for(int i=0; i<300; i++) {
        g_swapInputs[i].type = 0;
        g_swapInputs[i].ki.wVk = 0;
        g_swapInputs[i].ki.wScan = 0;
        g_swapInputs[i].ki.dwFlags = 0;
    }
    
    int idx = 0;
    for (int i = 0; i < backspaces; i++) {
        g_swapInputs[idx].type = INPUT_KEYBOARD;
        g_swapInputs[idx].ki.wVk = VK_BACK;
        idx++;
        g_swapInputs[idx].type = INPUT_KEYBOARD;
        g_swapInputs[idx].ki.wVk = VK_BACK;
        g_swapInputs[idx].ki.dwFlags = KEYEVENTF_KEYUP;
        idx++;
    }
    for (int i = 0; i < length; i++) {
        g_swapInputs[idx].type = INPUT_KEYBOARD;
        g_swapInputs[idx].ki.wScan = correctString[i];
        g_swapInputs[idx].ki.dwFlags = KEYEVENTF_UNICODE;
        idx++;
        g_swapInputs[idx].type = INPUT_KEYBOARD;
        g_swapInputs[idx].ki.wScan = correctString[i];
        g_swapInputs[idx].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
        idx++;
    }
    if (triggerVkey != 0) {
        g_swapInputs[idx].type = INPUT_KEYBOARD;
        g_swapInputs[idx].ki.wVk = triggerVkey;
        idx++;
        g_swapInputs[idx].type = INPUT_KEYBOARD;
        g_swapInputs[idx].ki.wVk = triggerVkey;
        g_swapInputs[idx].ki.dwFlags = KEYEVENTF_KEYUP;
        idx++;
    }
    SendInput(idx, g_swapInputs, sizeof(INPUT));
}

void EvaluateAndSwap(USHORT triggerVkey) {
    if (!g_isEnabled || g_wordLength <= 1 || !g_isWordValid) return;
    
    HWND hwnd = GetForegroundWindow();
    if (IsFullscreen(hwnd)) return;
    if ((GetKeyState(VK_CONTROL) & 0x8000) || (GetKeyState(VK_MENU) & 0x8000) || (GetKeyState(VK_LWIN) & 0x8000)) return;

    wchar_t rawEn[MAX_BUFFER];
    wchar_t mapAr[MAX_BUFFER];
    
    for (int i=0; i<g_wordLength; i++) {
        rawEn[i] = VKeyToEnChar(g_wordBuffer[i].vkey, g_wordBuffer[i].shifted);
        mapAr[i] = MapEnToAr(rawEn[i]);
        if ((rawEn[i] >= L'0' && rawEn[i] <= L'9') || rawEn[i] == L'@' || rawEn[i] == L'/' || rawEn[i] == L'\\' || rawEn[i] == L':') {
            return;
        }
    }
    rawEn[g_wordLength] = 0;
    mapAr[g_wordLength] = 0;
    
    int scoreEn = 0;
    int scoreAr = 0;
    
    // Trigram Scoring
    for(int i=0; i<g_wordLength-2; i++) {
        int i1 = CharToIndex(rawEn[i]), i2 = CharToIndex(rawEn[i+1]), i3 = CharToIndex(rawEn[i+2]);
        if (i1 != 63 && i2 != 63 && i3 != 63) {
            int score = TRIGRAM_SCORES[(i1 << 12) | (i2 << 6) | i3];
            if (score < 0) scoreEn += -score;
            if (score > 0) scoreAr += score;
        }
        
        int j1 = CharToIndex(mapAr[i]), j2 = CharToIndex(mapAr[i+1]), j3 = CharToIndex(mapAr[i+2]);
        if (j1 != 63 && j2 != 63 && j3 != 63) {
            int score = TRIGRAM_SCORES[(j1 << 12) | (j2 << 6) | j3];
            if (score < 0) scoreEn += -score;
            if (score > 0) scoreAr += score;
        }
    }
    
    // Bloom Filter Exact Matches (Split by space)
    int wordStart = 0;
    for (int i=0; i<=g_wordLength; i++) {
        if (i == g_wordLength || rawEn[i] == L' ') {
            int len = i - wordStart;
            if (len > 0) {
                if (CheckBloom(BLOOM_EN, &rawEn[wordStart], len)) scoreEn += 200;
                if (CheckBloom(BLOOM_AR, &mapAr[wordStart], len)) scoreAr += 200;
            }
            wordStart = i + 1;
        }
    }
    
    DWORD threadId = GetWindowThreadProcessId(hwnd, NULL);
    HKL hkl = GetKeyboardLayout(threadId);
    bool isCurrentAr = (PRIMARYLANGID(LOWORD(hkl)) == LANG_ARABIC);
    
    // Thresholds: Trigrams can reach hundreds. We need a strong bias.
    bool shouldBeAr = (scoreAr > scoreEn + 50 && scoreAr >= 100);
    bool shouldBeEn = (scoreEn > scoreAr + 50 && scoreEn >= 100);
    
    if (shouldBeAr && !isCurrentAr) {
        SwapAndRetype(mapAr, g_wordLength, triggerVkey, true);
        g_wordLength = 0; // Clear history after correcting
    }
    else if (shouldBeEn && isCurrentAr) {
        SwapAndRetype(rawEn, g_wordLength, triggerVkey, false);
        g_wordLength = 0; // Clear history after correcting
    }
}

void HandleKey(USHORT vkey, bool isDown) {
    if (!g_isEnabled) return;
    
    if (vkey == VK_SHIFT || vkey == VK_LSHIFT || vkey == VK_RSHIFT) {
        g_isShiftPressed = isDown;
        return;
    }
    if (vkey == VK_CAPITAL && isDown) {
        g_isCapsPressed = !g_isCapsPressed;
        return;
    }
    
    if (!isDown) return; 

    HWND currentWnd = GetForegroundWindow();
    if (g_wordLength == 0) {
        g_activeWindow = currentWnd;
        g_isWordValid = true;
    } else if (currentWnd != g_activeWindow) {
        g_wordLength = 0;
        g_activeWindow = currentWnd;
        g_isWordValid = true;
    }

    if ((GetKeyState(VK_CONTROL) & 0x8000) || (GetKeyState(VK_MENU) & 0x8000)) {
        g_wordLength = 0;
        return;
    }

    if (vkey == VK_SPACE || vkey == VK_RETURN) {
        if (g_wordLength > 0) {
            if (vkey == VK_SPACE) {
                if (g_wordLength < MAX_BUFFER - 1) {
                    g_wordBuffer[g_wordLength].vkey = VK_SPACE;
                    g_wordBuffer[g_wordLength].shifted = false;
                    g_wordLength++;
                }
                EvaluateAndSwap(0); 
            } else {
                EvaluateAndSwap(VK_RETURN);
            }
        }
        return;
    }

    if (vkey == VK_BACK) {
        if (g_wordLength > 0) g_wordLength--;
        if (g_wordLength < MAX_BUFFER) g_isWordValid = true;
        return;
    }
    
    if (vkey == VK_LBUTTON || vkey == VK_RBUTTON || (vkey >= VK_PRIOR && vkey <= VK_DOWN) || vkey == VK_ESCAPE || vkey == VK_TAB || vkey == VK_INSERT || vkey == VK_DELETE) {
        g_wordLength = 0;
        g_isWordValid = true;
        return;
    }
    
    if (g_wordLength < MAX_BUFFER) {
        bool shiftState = g_isShiftPressed ^ g_isCapsPressed;
        if (vkey < 'A' || vkey > 'Z') shiftState = g_isShiftPressed; 
        
        g_wordBuffer[g_wordLength].vkey = vkey;
        g_wordBuffer[g_wordLength].shifted = shiftState;
        g_wordLength++;
    } else {
        g_isWordValid = false;
    }
}

alignas(8) BYTE g_rawInputBuffer[1024];

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_INPUT) {
        UINT dwSize = 0;
        GetRawInputData((HRAWINPUT)lParam, RID_INPUT, NULL, &dwSize, sizeof(RAWINPUTHEADER));
        if (dwSize <= sizeof(g_rawInputBuffer) && GetRawInputData((HRAWINPUT)lParam, RID_INPUT, g_rawInputBuffer, &dwSize, sizeof(RAWINPUTHEADER)) == dwSize) {
            RAWINPUT* raw = (RAWINPUT*)g_rawInputBuffer;
            if (raw->header.dwType == RIM_TYPEKEYBOARD) {
                USHORT vkey = raw->data.keyboard.VKey;
                bool isDown = (raw->data.keyboard.Flags & RI_KEY_BREAK) == 0;
                HandleKey(vkey, isDown);
            }
        }
    } else if (msg == WM_TRAYICON) {
        if (lParam == WM_RBUTTONUP || lParam == WM_LBUTTONUP) {
            POINT pt;
            GetCursorPos(&pt);
            HMENU hMenu = CreatePopupMenu();
            AppendMenuW(hMenu, MF_STRING | MF_GRAYED, 0, L"NeuroShift AI - Ultimate");
            AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hMenu, MF_STRING | (g_isEnabled ? MF_CHECKED : MF_UNCHECKED), IDM_TOGGLE, L"Enable Auto-Correction");
            AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(hMenu, MF_STRING, IDM_EXIT, L"Exit Engine");
            SetForegroundWindow(hwnd);
            int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hwnd, NULL);
            DestroyMenu(hMenu);
            if (cmd == IDM_TOGGLE) g_isEnabled = !g_isEnabled;
            else if (cmd == IDM_EXIT) PostQuitMessage(0);
        }
    } else if (msg == g_msgTaskbarCreated) {
        Shell_NotifyIconW(NIM_ADD, &g_nid);
    } else if (msg == WM_QUERYENDSESSION) {
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        return TRUE;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

extern "C" void __cdecl mainCRTStartup() {
    g_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"NeuroShiftHidden";
    RegisterClassExW(&wc);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, wc.hInstance, NULL);
    RAWINPUTDEVICE rid[1];
    rid[0].usUsagePage = 0x01;
    rid[0].usUsage = 0x06;
    rid[0].dwFlags = RIDEV_INPUTSINK;
    rid[0].hwndTarget = hwnd;
    RegisterRawInputDevices(rid, 1, sizeof(rid[0]));
    g_isCapsPressed = (GetKeyState(VK_CAPITAL) & 0x0001) != 0;
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(NOTIFYICONDATAW);
    nid.hWnd = hwnd;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_APP + 1;
    nid.hIcon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(101)); // IDI_ICON = 101
    lstrcpyW(nid.szTip, L"NeuroShift AI (Running)");
    g_nid = nid;
    Shell_NotifyIconW(NIM_ADD, &g_nid);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    Shell_NotifyIconW(NIM_DELETE, &g_nid);
    ExitProcess(0);
}
