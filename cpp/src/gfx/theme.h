#pragma once
#include <d2d1.h>
#include <cstdint>

namespace cs2log {

inline D2D1_COLOR_F Rgba(uint32_t rgb, float a = 1.0f) {
    return D2D1::ColorF(
        ((rgb >> 16) & 0xFFu) / 255.0f,
        ((rgb >> 8) & 0xFFu) / 255.0f,
        (rgb & 0xFFu) / 255.0f,
        a
    );
}

struct Palette {
    bool is_light = false;
    D2D1_COLOR_F bg;
    D2D1_COLOR_F surface;
    D2D1_COLOR_F surface_hover;
    D2D1_COLOR_F border;
    D2D1_COLOR_F border_hair;
    D2D1_COLOR_F border_strong;
    D2D1_COLOR_F text;
    D2D1_COLOR_F text_sec;
    D2D1_COLOR_F text_muted;
    D2D1_COLOR_F accent;
    D2D1_COLOR_F accent_hover;
    D2D1_COLOR_F pri_bg;
    D2D1_COLOR_F pri_hover;
    D2D1_COLOR_F pri_text;
    D2D1_COLOR_F selected_row;
    D2D1_COLOR_F blue;
    D2D1_COLOR_F ok;
    D2D1_COLOR_F warn;
    D2D1_COLOR_F bad;
    D2D1_COLOR_F alert_bad_bg;
    D2D1_COLOR_F alert_bad_border;
    D2D1_COLOR_F alert_bad_text;
    D2D1_COLOR_F alert_warn_bg;
    D2D1_COLOR_F alert_warn_border;
    D2D1_COLOR_F alert_warn_text;
    D2D1_COLOR_F track_bg;
    D2D1_COLOR_F seg_track;
    D2D1_COLOR_F seg_active;
    D2D1_COLOR_F grid_line;
    D2D1_COLOR_F crosshair;
    D2D1_COLOR_F milestone_line;
    D2D1_COLOR_F scroll_thumb;
    D2D1_COLOR_F tooltip_bg;
    D2D1_COLOR_F combo_sel_bg;
    D2D1_COLOR_F modal_scrim;

    static Palette Get(bool light) {
        Palette p{};
        p.is_light = light;
        if (!light) {
            p.bg = Rgba(0x0C0F14);
            p.surface = Rgba(0x131720);
            p.surface_hover = Rgba(0x191F2B);
            p.border = Rgba(0x1F2633);
            p.border_hair = Rgba(0x1A202B);
            p.border_strong = Rgba(0x2E3748);
            p.text = Rgba(0xECEFF4);
            p.text_sec = Rgba(0x9AA5B8);
            p.text_muted = Rgba(0x7C889C);
            p.accent = Rgba(0xE5A93C);
            p.accent_hover = Rgba(0xEFB851);
            p.pri_bg = Rgba(0xE8ECF4);
            p.pri_hover = Rgba(0xFFFFFF);
            p.pri_text = Rgba(0x0F131A);
            p.selected_row = Rgba(0x1E2532);
            p.blue = Rgba(0x58A6FF);
            p.ok = Rgba(0x34D399);
            p.warn = Rgba(0xF59E0B);
            p.bad = Rgba(0xF87171);
            p.alert_bad_bg = Rgba(0x261419);
            p.alert_bad_border = Rgba(0x662930);
            p.alert_bad_text = Rgba(0xFCA5A5);
            p.alert_warn_bg = Rgba(0x261E11);
            p.alert_warn_border = Rgba(0x664B1A);
            p.alert_warn_text = Rgba(0xFCD34D);
            p.track_bg = Rgba(0x1E2430);
            p.seg_track = Rgba(0x0E1219);
            p.seg_active = Rgba(0x242D3E);
            p.grid_line = Rgba(0xFFFFFF, 0.06f);
            p.crosshair = Rgba(0xFFFFFF, 0.22f);
            p.milestone_line = Rgba(0xE5A93C, 0.48f);
            p.scroll_thumb = Rgba(0x323B4B);
            p.tooltip_bg = Rgba(0x0F131A);
            p.combo_sel_bg = Rgba(0x222B3B);
            p.modal_scrim = Rgba(0x000000, 0.56f);
        } else {
            p.bg = Rgba(0xF4F6F9);
            p.surface = Rgba(0xFFFFFF);
            p.surface_hover = Rgba(0xEDF1F6);
            p.border = Rgba(0xDCE2EC);
            p.border_hair = Rgba(0xE6EBF2);
            p.border_strong = Rgba(0xC2CCD9);
            p.text = Rgba(0x111827);
            p.text_sec = Rgba(0x4B5563);
            p.text_muted = Rgba(0x6B7280);
            p.accent = Rgba(0xB36B00);
            p.accent_hover = Rgba(0x985A00);
            p.pri_bg = Rgba(0x181D27);
            p.pri_hover = Rgba(0x2B3344);
            p.pri_text = Rgba(0xF8FAFC);
            p.selected_row = Rgba(0xEEF2F8);
            p.blue = Rgba(0x1D6FE2);
            p.ok = Rgba(0x0D9462);
            p.warn = Rgba(0xB86B00);
            p.bad = Rgba(0xDC2626);
            p.alert_bad_bg = Rgba(0xFEF2F2);
            p.alert_bad_border = Rgba(0xFECACA);
            p.alert_bad_text = Rgba(0xB91C1C);
            p.alert_warn_bg = Rgba(0xFFFBEB);
            p.alert_warn_border = Rgba(0xFDE68A);
            p.alert_warn_text = Rgba(0x92400E);
            p.track_bg = Rgba(0xE5EAF1);
            p.seg_track = Rgba(0xE5EBF3);
            p.seg_active = Rgba(0xFFFFFF);
            p.grid_line = Rgba(0x000000, 0.08f);
            p.crosshair = Rgba(0x000000, 0.25f);
            p.milestone_line = Rgba(0xC67D0E, 0.50f);
            p.scroll_thumb = Rgba(0xC2CCD9);
            p.tooltip_bg = Rgba(0xFFFFFF);
            p.combo_sel_bg = Rgba(0xEBF2FC);
            p.modal_scrim = Rgba(0x0F172A, 0.36f);
        }
        return p;
    }
};

} // namespace cs2log
