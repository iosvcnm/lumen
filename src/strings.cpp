// lumen strings — 多语言：字符串表 + tr/ApplyLang
#include "lumen.h"

const wchar_t* tr(int id){ return (g_lang == 2) ? STR_EN[id] : STR_CN[id]; }

void ApplyLang(){
    TouchPageCache();                        // 子页文字全部随语言变化，内容缓存作废
    int v = RegGet(L"Lang", 0);
    g_langPref = v;                          // 设置页显示用原始偏好（0=跟随系统）
    if (v == 0) {
        WORD u = GetUserDefaultUILanguage();
        g_lang = (u >= 0x0800 && (u & 0xFF00) == 0x0800 && PRIMARYLANGID(u) == LANG_CHINESE) ? 1 : 2;
    } else {
        g_lang = v;   // 1 中文 / 2 English
    }
}

// 全程序统一字体族：中文界面用微软雅黑 UI，其它用 Segoe UI。
// 中文系统也可能没装雅黑（精简版 / Server）：用 GDI 枚举字体族名确认存在，查不到就回退 Segoe UI，
// 避免 GDI+ 静默落到默认字体导致字距/基线漂移。探测不依赖 GDI+ 初始化（LoadConfig 时 GDI+ 尚未 startup）。
// 英文界面下的中文（自定义显示器名等）由 GDI+ 字体链接自动补字，无需特殊处理。
static int CALLBACK FontExistsProc(const LOGFONTW* lf, const TEXTMETRICW*, DWORD, LPARAM res){
    *(bool*)res = (wcsicmp(lf->lfFaceName, kFontCJK) == 0);
    return *(bool*)res ? 0 : 1;              // 找到即停止枚举
}
static bool CjkFontInstalled(){
    bool found = false;
    HDC dc = GetDC(nullptr);
    LOGFONTW lf{};
    lf.lfCharSet = DEFAULT_CHARSET;
    wcsncpy(lf.lfFaceName, kFontCJK, LF_FACESIZE - 1);
    EnumFontFamiliesExW(dc, &lf, FontExistsProc, (LPARAM)&found, 0);
    ReleaseDC(nullptr, dc);
    return found;
}
const wchar_t* UiFont(){
    static int cachedLang = -1;
    static const wchar_t* cached = nullptr;
    if (cachedLang == g_lang && cached) return cached;
    cached = (g_lang == 1 && CjkFontInstalled()) ? kFontCJK : kFontLatin;
    cachedLang = g_lang;
    return cached;
}

