#include "widgets/module_icons.h"

#include <cmath>
#include <winrt/base.h>

namespace gili {

namespace {

void draw_arc_segment(
    ID2D1DeviceContext* dc,
    ID2D1Factory* factory,
    float cx,
    float cy,
    float radius,
    float start_deg,
    float sweep_deg,
    ID2D1Brush* brush,
    float stroke_w,
    ID2D1StrokeStyle* style
) {
    if (!dc || !factory || !brush || radius <= 0.5f || std::abs(sweep_deg) < 1.0f) return;
    constexpr float kPi = 3.14159265f;
    float a0 = start_deg * kPi / 180.0f;
    float a1 = (start_deg + sweep_deg) * kPi / 180.0f;
    D2D1_POINT_2F p0 = D2D1::Point2F(cx + std::cos(a0) * radius, cy + std::sin(a0) * radius);
    D2D1_POINT_2F p1 = D2D1::Point2F(cx + std::cos(a1) * radius, cy + std::sin(a1) * radius);

    winrt::com_ptr<ID2D1PathGeometry> geo;
    if (FAILED(factory->CreatePathGeometry(geo.put())) || !geo) return;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(sink.put())) || !sink) return;
    sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
    D2D1_ARC_SEGMENT arc{};
    arc.point = p1;
    arc.size = D2D1::SizeF(radius, radius);
    arc.rotationAngle = 0.0f;
    arc.sweepDirection = (sweep_deg >= 0.0f) ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE;
    arc.arcSize = (std::abs(sweep_deg) > 180.0f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
    sink->AddArc(arc);
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    dc->DrawGeometry(geo.get(), brush, stroke_w, style);
}

} // namespace

void draw_module_vector_icon(
    ID2D1DeviceContext* dc,
    ID2D1Factory* factory,
    ModuleIconKind kind,
    float cx,
    float cy,
    float size,
    ID2D1Brush* br,
    ID2D1Brush* accent_br,
    ID2D1StrokeStyle* rs
) {
    if (!dc || !br) return;
    const float r = size * 0.5f;
    const float sw = std::max(1.25f, size * 0.105f);
    ID2D1Brush* ab = accent_br ? accent_br : br;

    switch (kind) {
        case ModuleIconKind::Calendar:
        case ModuleIconKind::CalendarGrid: {
            D2D1_ROUNDED_RECT box = D2D1::RoundedRect(D2D1::RectF(cx - r * 0.78f, cy - r * 0.62f, cx + r * 0.78f, cy + r * 0.80f), 2.2f, 2.2f);
            dc->DrawRoundedRectangle(box, br, sw);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.75f, cy - r * 0.22f), D2D1::Point2F(cx + r * 0.75f, cy - r * 0.22f), br, sw);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.36f, cy - r * 0.86f), D2D1::Point2F(cx - r * 0.36f, cy - r * 0.45f), ab, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx + r * 0.36f, cy - r * 0.86f), D2D1::Point2F(cx + r * 0.36f, cy - r * 0.45f), ab, sw, rs);
            break;
        }
        case ModuleIconKind::CheckCircle: {
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.78f, r * 0.78f), br, sw);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.34f, cy + r * 0.02f), D2D1::Point2F(cx - r * 0.08f, cy + r * 0.30f), ab, sw * 1.1f, rs);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.08f, cy + r * 0.30f), D2D1::Point2F(cx + r * 0.38f, cy - r * 0.26f), ab, sw * 1.1f, rs);
            break;
        }
        case ModuleIconKind::Timer:
        case ModuleIconKind::Clock: {
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.76f, r * 0.76f), br, sw);
            dc->DrawLine(D2D1::Point2F(cx, cy), D2D1::Point2F(cx, cy - r * 0.44f), br, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx, cy), D2D1::Point2F(cx + r * 0.34f, cy + r * 0.16f), ab, sw, rs);
            break;
        }
        case ModuleIconKind::Note:
        case ModuleIconKind::Book: {
            D2D1_ROUNDED_RECT doc = D2D1::RoundedRect(D2D1::RectF(cx - r * 0.64f, cy - r * 0.80f, cx + r * 0.64f, cy + r * 0.80f), 2.0f, 2.0f);
            dc->DrawRoundedRectangle(doc, br, sw);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.34f, cy - r * 0.22f), D2D1::Point2F(cx + r * 0.34f, cy - r * 0.22f), ab, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.34f, cy + r * 0.18f), D2D1::Point2F(cx + r * 0.24f, cy + r * 0.18f), br, sw, rs);
            break;
        }
        case ModuleIconKind::Clipboard: {
            D2D1_ROUNDED_RECT board = D2D1::RoundedRect(D2D1::RectF(cx - r * 0.64f, cy - r * 0.64f, cx + r * 0.64f, cy + r * 0.82f), 2.0f, 2.0f);
            dc->DrawRoundedRectangle(board, br, sw);
            D2D1_ROUNDED_RECT clip = D2D1::RoundedRect(D2D1::RectF(cx - r * 0.30f, cy - r * 0.86f, cx + r * 0.30f, cy - r * 0.48f), 1.5f, 1.5f);
            dc->FillRoundedRectangle(clip, ab);
            break;
        }
        case ModuleIconKind::Droplet: {
            dc->DrawLine(D2D1::Point2F(cx, cy - r * 0.82f), D2D1::Point2F(cx - r * 0.56f, cy + r * 0.14f), ab, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx, cy - r * 0.82f), D2D1::Point2F(cx + r * 0.56f, cy + r * 0.14f), ab, sw, rs);
            draw_arc_segment(dc, factory, cx, cy + r * 0.22f, r * 0.56f, 0.0f, 180.0f, ab, sw, rs);
            break;
        }
        case ModuleIconKind::Cpu: {
            D2D1_ROUNDED_RECT chip = D2D1::RoundedRect(D2D1::RectF(cx - r * 0.52f, cy - r * 0.52f, cx + r * 0.52f, cy + r * 0.52f), 2.0f, 2.0f);
            dc->DrawRoundedRectangle(chip, br, sw);
            dc->FillRectangle(D2D1::RectF(cx - r * 0.20f, cy - r * 0.20f, cx + r * 0.20f, cy + r * 0.20f), ab);
            for (float off : { -0.26f, 0.26f }) {
                dc->DrawLine(D2D1::Point2F(cx + r * off, cy - r * 0.84f), D2D1::Point2F(cx + r * off, cy - r * 0.56f), br, sw * 0.9f, rs);
                dc->DrawLine(D2D1::Point2F(cx + r * off, cy + r * 0.56f), D2D1::Point2F(cx + r * off, cy + r * 0.84f), br, sw * 0.9f, rs);
                dc->DrawLine(D2D1::Point2F(cx - r * 0.84f, cy + r * off), D2D1::Point2F(cx - r * 0.56f, cy + r * off), br, sw * 0.9f, rs);
                dc->DrawLine(D2D1::Point2F(cx + r * 0.56f, cy + r * off), D2D1::Point2F(cx + r * 0.84f, cy + r * off), br, sw * 0.9f, rs);
            }
            break;
        }
        case ModuleIconKind::Wifi:
        case ModuleIconKind::Radio: {
            draw_arc_segment(dc, factory, cx, cy + r * 0.45f, r * 0.96f, 225.0f, 90.0f, br, sw, rs);
            draw_arc_segment(dc, factory, cx, cy + r * 0.45f, r * 0.58f, 225.0f, 90.0f, ab, sw, rs);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy + r * 0.46f), sw * 0.9f, sw * 0.9f), ab);
            break;
        }
        case ModuleIconKind::Battery: {
            D2D1_ROUNDED_RECT b = D2D1::RoundedRect(D2D1::RectF(cx - r * 0.82f, cy - r * 0.46f, cx + r * 0.64f, cy + r * 0.46f), 2.0f, 2.0f);
            dc->DrawRoundedRectangle(b, br, sw);
            dc->FillRectangle(D2D1::RectF(cx + r * 0.68f, cy - r * 0.22f, cx + r * 0.88f, cy + r * 0.22f), br);
            dc->FillRectangle(D2D1::RectF(cx - r * 0.64f, cy - r * 0.26f, cx + r * 0.24f, cy + r * 0.26f), ab);
            break;
        }
        case ModuleIconKind::Speaker:
        case ModuleIconKind::Headphones: {
            dc->DrawRectangle(D2D1::RectF(cx - r * 0.72f, cy - r * 0.28f, cx - r * 0.32f, cy + r * 0.28f), br, sw);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.30f, cy - r * 0.28f), D2D1::Point2F(cx + r * 0.16f, cy - r * 0.62f), br, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.30f, cy + r * 0.28f), D2D1::Point2F(cx + r * 0.16f, cy + r * 0.62f), br, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx + r * 0.16f, cy - r * 0.62f), D2D1::Point2F(cx + r * 0.16f, cy + r * 0.62f), br, sw, rs);
            draw_arc_segment(dc, factory, cx + r * 0.24f, cy, r * 0.44f, -48.0f, 96.0f, ab, sw, rs);
            break;
        }
        case ModuleIconKind::Desktop:
        case ModuleIconKind::Launcher: {
            float g = r * 0.12f;
            float s = r * 0.62f;
            dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - s - g, cy - s - g, cx - g, cy - g), 1.6f, 1.6f), br, sw * 0.9f);
            dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + g, cy - s - g, cx + s + g, cy - g), 1.6f, 1.6f), ab, sw * 0.9f);
            dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - s - g, cy + g, cx - g, cy + s + g), 1.6f, 1.6f), br, sw * 0.9f);
            dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + g, cy + g, cx + s + g, cy + s + g), 1.6f, 1.6f), br, sw * 0.9f);
            break;
        }
        case ModuleIconKind::Moon:
        case ModuleIconKind::Crescent: {
            draw_arc_segment(dc, factory, cx, cy, r * 0.72f, 40.0f, 240.0f, ab, sw * 1.15f, rs);
            draw_arc_segment(dc, factory, cx + r * 0.26f, cy - r * 0.16f, r * 0.50f, 90.0f, 150.0f, ab, sw, rs);
            break;
        }
        case ModuleIconKind::Music: {
            dc->DrawLine(D2D1::Point2F(cx - r * 0.22f, cy + r * 0.45f), D2D1::Point2F(cx - r * 0.22f, cy - r * 0.56f), br, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx + r * 0.52f, cy + r * 0.30f), D2D1::Point2F(cx + r * 0.52f, cy - r * 0.70f), br, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.22f, cy - r * 0.56f), D2D1::Point2F(cx + r * 0.52f, cy - r * 0.70f), br, sw * 1.2f, rs);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - r * 0.40f, cy + r * 0.48f), r * 0.24f, r * 0.20f), br);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + r * 0.34f, cy + r * 0.34f), r * 0.24f, r * 0.20f), br);
            break;
        }
        case ModuleIconKind::CloudSun: {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + r * 0.26f, cy - r * 0.28f), r * 0.36f, r * 0.36f), ab);
            D2D1_ROUNDED_RECT cl = D2D1::RoundedRect(D2D1::RectF(cx - r * 0.78f, cy - r * 0.04f, cx + r * 0.56f, cy + r * 0.62f), r * 0.32f, r * 0.32f);
            dc->FillRoundedRectangle(cl, br);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - r * 0.20f, cy - r * 0.06f), r * 0.38f, r * 0.34f), br);
            break;
        }
        case ModuleIconKind::Globe: {
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.76f, r * 0.76f), br, sw);
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.36f, r * 0.76f), ab, sw * 0.9f);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.74f, cy), D2D1::Point2F(cx + r * 0.74f, cy), br, sw * 0.85f);
            break;
        }
        case ModuleIconKind::Waveform:
        case ModuleIconKind::Sliders: {
            const float hs[4] = { 0.35f, 0.78f, 0.52f, 0.68f };
            for (int i = 0; i < 4; ++i) {
                float x = cx - r * 0.60f + static_cast<float>(i) * (r * 0.40f);
                dc->DrawLine(D2D1::Point2F(x, cy + r * 0.62f), D2D1::Point2F(x, cy + r * 0.62f - r * 1.24f * hs[i]), (i % 2 == 1) ? ab : br, sw * 1.1f, rs);
            }
            break;
        }
        case ModuleIconKind::Flame: {
            dc->DrawLine(D2D1::Point2F(cx, cy - r * 0.84f), D2D1::Point2F(cx - r * 0.54f, cy + r * 0.20f), ab, sw * 1.15f, rs);
            dc->DrawLine(D2D1::Point2F(cx, cy - r * 0.84f), D2D1::Point2F(cx + r * 0.54f, cy + r * 0.20f), ab, sw * 1.15f, rs);
            draw_arc_segment(dc, factory, cx, cy + r * 0.24f, r * 0.54f, 0.0f, 180.0f, ab, sw * 1.15f, rs);
            break;
        }
        case ModuleIconKind::Camera: {
            D2D1_ROUNDED_RECT body = D2D1::RoundedRect(D2D1::RectF(cx - r * 0.80f, cy - r * 0.44f, cx + r * 0.80f, cy + r * 0.66f), 2.4f, 2.4f);
            dc->DrawRoundedRectangle(body, br, sw);
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy + r * 0.12f), r * 0.30f, r * 0.30f), ab, sw);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.26f, cy - r * 0.64f), D2D1::Point2F(cx + r * 0.26f, cy - r * 0.64f), br, sw, rs);
            break;
        }
        case ModuleIconKind::Thermometer: {
            dc->DrawLine(D2D1::Point2F(cx, cy - r * 0.78f), D2D1::Point2F(cx, cy + r * 0.28f), br, sw * 1.6f, rs);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy + r * 0.46f), r * 0.32f, r * 0.32f), ab);
            break;
        }
        case ModuleIconKind::HardDrive:
        case ModuleIconKind::Inbox: {
            D2D1_ROUNDED_RECT box = D2D1::RoundedRect(D2D1::RectF(cx - r * 0.80f, cy - r * 0.42f, cx + r * 0.80f, cy + r * 0.56f), 2.4f, 2.4f);
            dc->DrawRoundedRectangle(box, br, sw);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + r * 0.42f, cy + r * 0.10f), r * 0.14f, r * 0.14f), ab);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.48f, cy + r * 0.10f), D2D1::Point2F(cx + r * 0.10f, cy + r * 0.10f), br, sw, rs);
            break;
        }
        case ModuleIconKind::Play: {
            dc->DrawLine(D2D1::Point2F(cx - r * 0.38f, cy - r * 0.60f), D2D1::Point2F(cx + r * 0.58f, cy), br, sw * 1.2f, rs);
            dc->DrawLine(D2D1::Point2F(cx + r * 0.58f, cy), D2D1::Point2F(cx - r * 0.38f, cy + r * 0.60f), br, sw * 1.2f, rs);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.38f, cy + r * 0.60f), D2D1::Point2F(cx - r * 0.38f, cy - r * 0.60f), br, sw * 1.2f, rs);
            break;
        }
        case ModuleIconKind::Quote:
        case ModuleIconKind::Code: {
            dc->DrawLine(D2D1::Point2F(cx - r * 0.28f, cy - r * 0.44f), D2D1::Point2F(cx - r * 0.72f, cy), ab, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.72f, cy), D2D1::Point2F(cx - r * 0.28f, cy + r * 0.44f), ab, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx + r * 0.28f, cy - r * 0.44f), D2D1::Point2F(cx + r * 0.72f, cy), br, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx + r * 0.72f, cy), D2D1::Point2F(cx + r * 0.28f, cy + r * 0.44f), br, sw, rs);
            break;
        }
        case ModuleIconKind::Shield: {
            dc->DrawLine(D2D1::Point2F(cx, cy - r * 0.82f), D2D1::Point2F(cx + r * 0.68f, cy - r * 0.46f), br, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx, cy - r * 0.82f), D2D1::Point2F(cx - r * 0.68f, cy - r * 0.46f), br, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.68f, cy - r * 0.46f), D2D1::Point2F(cx, cy + r * 0.82f), br, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx + r * 0.68f, cy - r * 0.46f), D2D1::Point2F(cx, cy + r * 0.82f), br, sw, rs);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.20f, r * 0.20f), ab);
            break;
        }
        case ModuleIconKind::Hourglass: {
            dc->DrawLine(D2D1::Point2F(cx - r * 0.56f, cy - r * 0.74f), D2D1::Point2F(cx + r * 0.56f, cy - r * 0.74f), br, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.56f, cy + r * 0.74f), D2D1::Point2F(cx + r * 0.56f, cy + r * 0.74f), br, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.48f, cy - r * 0.72f), D2D1::Point2F(cx + r * 0.48f, cy + r * 0.72f), ab, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx + r * 0.48f, cy - r * 0.72f), D2D1::Point2F(cx - r * 0.48f, cy + r * 0.72f), ab, sw, rs);
            break;
        }
        case ModuleIconKind::Calculator: {
            D2D1_ROUNDED_RECT calc = D2D1::RoundedRect(D2D1::RectF(cx - r * 0.62f, cy - r * 0.78f, cx + r * 0.62f, cy + r * 0.78f), 2.0f, 2.0f);
            dc->DrawRoundedRectangle(calc, br, sw);
            dc->FillRectangle(D2D1::RectF(cx - r * 0.38f, cy - r * 0.54f, cx + r * 0.38f, cy - r * 0.24f), ab);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - r * 0.24f, cy + r * 0.12f), 1.2f, 1.2f), br);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + r * 0.24f, cy + r * 0.12f), 1.2f, 1.2f), br);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - r * 0.24f, cy + r * 0.44f), 1.2f, 1.2f), br);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + r * 0.24f, cy + r * 0.44f), 1.2f, 1.2f), ab);
            break;
        }
        case ModuleIconKind::Wind: {
            dc->DrawLine(D2D1::Point2F(cx - r * 0.72f, cy - r * 0.24f), D2D1::Point2F(cx + r * 0.56f, cy - r * 0.24f), br, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.56f, cy + r * 0.16f), D2D1::Point2F(cx + r * 0.72f, cy + r * 0.16f), ab, sw, rs);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.72f, cy + r * 0.52f), D2D1::Point2F(cx + r * 0.26f, cy + r * 0.52f), br, sw, rs);
            break;
        }
        case ModuleIconKind::Sun: {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.42f, r * 0.42f), ab);
            for (int i = 0; i < 8; ++i) {
                float a = static_cast<float>(i) * 3.14159265f * 0.25f;
                dc->DrawLine(
                    D2D1::Point2F(cx + std::cos(a) * r * 0.60f, cy + std::sin(a) * r * 0.60f),
                    D2D1::Point2F(cx + std::cos(a) * r * 0.84f, cy + std::sin(a) * r * 0.84f),
                    ab, sw * 0.9f, rs
                );
            }
            break;
        }
        case ModuleIconKind::Leaf: {
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.64f, r * 0.46f), ab, sw);
            dc->DrawLine(D2D1::Point2F(cx - r * 0.54f, cy + r * 0.42f), D2D1::Point2F(cx + r * 0.44f, cy - r * 0.34f), br, sw, rs);
            break;
        }
        case ModuleIconKind::Smile: {
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.76f, r * 0.76f), br, sw);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - r * 0.26f, cy - r * 0.16f), 1.3f, 1.3f), br);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + r * 0.26f, cy - r * 0.16f), 1.3f, 1.3f), br);
            draw_arc_segment(dc, factory, cx, cy + r * 0.04f, r * 0.40f, 25.0f, 130.0f, ab, sw, rs);
            break;
        }
        case ModuleIconKind::Eye: {
            draw_arc_segment(dc, factory, cx, cy + r * 0.34f, r * 0.84f, 220.0f, 100.0f, br, sw, rs);
            draw_arc_segment(dc, factory, cx, cy - r * 0.34f, r * 0.84f, 40.0f, 100.0f, br, sw, rs);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.24f, r * 0.24f), ab);
            break;
        }
    }
}

} // namespace gili
