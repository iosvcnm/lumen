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

