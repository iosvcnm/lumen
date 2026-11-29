// lumen theme — 主题：色板与 LoadTheme
#include "lumen.h"

Pal DarkPal(){
    Pal p{};
    p.bg1       = Color(255, 38, 48, 63);      // 深哑光午夜石板
    p.bg2       = Color(255, 20, 27, 39);
    p.ring      = Color(255, 46, 58, 76);
    p.dotOn     = Color(255, 232, 192, 122);   // 琥珀刻度
    p.dotOff    = Color(255, 58, 70, 90);
    p.knob1     = Color(255, 58, 70, 90);      // 旋钮环受光面
    p.knob2     = Color(255, 28, 37, 52);      // 背光面
    p.knobEdge  = Color(255, 62, 76, 100);
    p.icon      = Color(255, 240, 184, 94);    // 琥珀发光图标
    p.iconHi    = Color(70, 255, 224, 150);
    p.text      = Color(255, 233, 240, 249);
    p.sub       = Color(255, 146, 162, 186);
    p.hint      = Color(255, 92, 108, 134);
    p.pill      = Color(255, 40, 50, 67);
    p.pillEdge  = Color(255, 58, 70, 92);
    p.btn1      = Color(255, 54, 66, 86);
    p.btn2      = Color(255, 30, 39, 54);
    p.shadow    = Color(120, 0, 0, 0);
    p.track     = Color(255, 34, 44, 61);
    p.trackShade= Color(255, 9, 13, 21);
    p.prog      = Color(255, 240, 184, 94);
    p.progDot   = Color(255, 255, 217, 143);
    p.pillHover = Color(255, 48, 60, 79);
    p.menuBg    = Color(252, 30, 42, 58);
    p.menuHover = Color(255, 48, 62, 84);
    p.danger    = Color(255, 226, 130, 130);
    p.osdBg     = Color(240, 24, 34, 48);
    p.osdText   = Color(255, 240, 245, 252);
    p.osdSub    = Color(255, 168, 184, 204);
    p.border    = Color(30, 255, 255, 255);
    p.raisedHi  = Color(36, 255, 255, 255);
    p.raisedSh  = Color(120, 0, 0, 0);
    p.disc      = Color(255, 31, 41, 56);
    p.discSh    = Color(255, 9, 13, 21);
    p.panelBg    = Color(255, 38, 48, 63);      // Phase 4 统一深色平面化，先镜像现底色
    p.panelBorder= Color(30, 255, 255, 255);
    return p;
}

Pal LightPal(){
    Pal p{};
    p.bg1       = Color(255, 247, 250, 253);   // 黏土白 / 温润浅灰蓝
    p.bg2       = Color(255, 232, 238, 246);
    p.ring      = Color(255, 246, 249, 253);
    p.dotOn     = Color(255, 143, 163, 190);
    p.dotOff    = Color(255, 214, 223, 235);
    p.knob1     = Color(255, 253, 254, 255);   // 旋钮环受光面
    p.knob2     = Color(255, 219, 228, 240);   // 背光面
    p.knobEdge  = Color(255, 203, 214, 230);
    p.icon      = Color(255, 146, 166, 194);   // 浮雕太阳
    p.iconHi    = Color(230, 255, 255, 255);
    p.text      = Color(255, 52, 68, 90);
    p.sub       = Color(255, 124, 140, 164);
    p.hint      = Color(255, 168, 180, 198);
    p.pill      = Color(255, 246, 250, 254);
    p.pillEdge  = Color(255, 216, 225, 238);
    p.btn1      = Color(255, 251, 253, 255);
    p.btn2      = Color(255, 231, 238, 248);
    p.shadow    = Color(70, 118, 136, 162);
    p.track     = Color(255, 229, 236, 245);
    p.trackShade= Color(255, 203, 214, 229);
    p.prog      = Color(255, 46, 74, 107);     // 深蓝进度弧
    p.progDot   = Color(255, 70, 97, 138);
    p.pillHover = Color(255, 236, 242, 250);
    p.menuBg    = Color(253, 255, 255, 255);
    p.menuHover = Color(255, 233, 241, 250);
    p.danger    = Color(255, 176, 74, 74);
    p.osdBg     = Color(246, 251, 253, 255);
    p.osdText   = Color(255, 58, 76, 98);
    p.osdSub    = Color(255, 126, 146, 170);
    p.border    = Color(26, 120, 150, 185);
    p.raisedHi  = Color(215, 255, 255, 255);
    p.raisedSh  = Color(85, 122, 138, 164);
    p.disc      = Color(255, 238, 243, 249);
    p.discSh    = Color(255, 200, 211, 226);
    p.panelBg    = Color(255, 0xF9, 0xFB, 0xFE);   // 陶瓷白：高洁净度冷白平底
    p.panelBorder= Color(255, 0xE2, 0xE8, 0xF0);   // 1px 极浅冷灰细边
    return p;
}

NeuPal DarkNeu(){
    NeuPal p{};
    p.bgCanvas    = Color(255, 0x13, 0x1B, 0x26);
    p.bgBase      = Color(255, 0x18, 0x22, 0x30);
    p.highlight   = Color(0x88, 0x2B, 0x3A, 0x4E);
    p.shadow      = Color(0xDD, 0x07, 0x0B, 0x11);
    p.trackWell   = Color(255, 0x10, 0x17, 0x20);
    p.dotOff      = Color(255, 0x36, 0x48, 0x5E);   // 深色模式提亮未激活刻度
    p.dotOn       = Color(255, 0xE8, 0xB4, 0x5A);
    p.dotGlow     = Color(0x99, 0xF5, 0xB9, 0x52);   // 规范：0x99 琥珀光晕
    p.textPrimary = Color(255, 0xF2, 0xBE, 0x63);
    p.textMuted   = Color(255, 0x6B, 0x7B, 0x8E);
    return p;
}

NeuPal LightNeu(){
    NeuPal p{};
    p.bgCanvas    = Color(255, 0xE8, 0xEE, 0xF5);
    p.bgBase      = Color(255, 0xED, 0xF2, 0xF8);
    p.highlight   = Color(0xCC, 0xFF, 0xFF, 0xFF);
    p.shadow      = Color(0xAA, 0xB8, 0xC6, 0xD8);
    p.trackWell   = Color(255, 0xDC, 0xE4, 0xEE);
    p.dotOff      = Color(255, 0xBC, 0xC7, 0xD6);   // 规范：提对比，让整圈轮廓更清晰
    p.dotOn       = Color(255, 0x4B, 0x64, 0x84);
    p.dotGlow     = Color(0x44, 0x4B, 0x64, 0x84);
    p.textPrimary = Color(255, 0x2E, 0x43, 0x5C);
    p.textMuted   = Color(255, 0x7B, 0x8C, 0xA1);
    return p;
}

void LoadTheme(){
    TouchPageCache();                        // 调色板整体变化
    int mode = g_cfgTheme;
    if (mode == 0) {
        DWORD v = 1, n = sizeof(v), t = 0;
        if (RegGetValueW(HKEY_CURRENT_USER,
                L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                L"AppsUseLightTheme", RRF_RT_REG_DWORD, &t, &v, &n) == ERROR_SUCCESS)
            g_dark = (v == 0);
        else
            g_dark = false;
    } else {
        g_dark = (mode == 2);
    }
    g_pal = g_dark ? DarkPal()  : LightPal();
    g_neu = g_dark ? DarkNeu()  : LightNeu();
    InvalidateBaseCache();                   // 主题切换 → 主面板静态层重建

    BadgeInvalidate();                       // 贴片读数颜色跟随任务栏亮暗（任务栏主题独立于应用主题）
}

