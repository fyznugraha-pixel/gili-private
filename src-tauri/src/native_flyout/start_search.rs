use std::collections::HashSet;

use crate::native_d2d::{D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign};
use crate::windows_pinned_apps::WindowsPinnedApp;
use crate::windows_start_search::RecentFileItem;

use super::cache::FlyoutDataSnapshot;
use super::ui::{hovered, ts, FlyoutHitAction, FlyoutHitRegion, FlyoutPalette, FlyoutUiState};

#[derive(Clone, Debug)]
pub enum SearchMatchKind { App(WindowsPinnedApp), File(RecentFileItem) }

#[derive(Clone, Debug)]
pub struct SearchMatch {
    pub title: String, pub subtitle: String, pub icon_key: String, pub icon_b64: Option<String>,
    pub score: i32, pub kind: SearchMatchKind,
}

pub fn score_prefix_match(name: &str, query_lower: &str, pinned_bonus: i32) -> i32 {
    if query_lower.is_empty() { return 10 + pinned_bonus; }
    let lower = name.trim().to_ascii_lowercase();
    if lower == query_lower { 1000 + pinned_bonus }
    else if lower.starts_with(query_lower) { 600 + pinned_bonus }
    else if lower.split(|c: char| !c.is_alphanumeric()).any(|w| w.starts_with(query_lower)) { 300 + pinned_bonus }
    else if lower.contains(query_lower) { 100 + pinned_bonus }
    else { 0 }
}

pub fn rank_search_matches(query: &str, pinned: &[WindowsPinnedApp], installed: &[WindowsPinnedApp], recent: &[RecentFileItem]) -> Vec<SearchMatch> {
    let q = query.trim().to_ascii_lowercase();
    let pinned_names: HashSet<String> = pinned.iter().map(|a| a.name.trim().to_ascii_lowercase()).collect();
    let mut seen: HashSet<String> = HashSet::new();
    let mut out = Vec::new();
    for app in pinned.iter().chain(installed.iter()) {
        let key = app.name.trim().to_ascii_lowercase();
        if key.is_empty() || !seen.insert(key.clone()) { continue; }
        let bonus = if pinned_names.contains(&key) { 40 } else { 0 };
        let sc = score_prefix_match(&app.name, &q, bonus);
        if sc > 0 {
            out.push(SearchMatch {
                title: app.name.clone(), subtitle: if bonus > 0 { "Pinned App".into() } else { "App".into() },
                icon_key: format!("app:{}", app.id), icon_b64: app.icon_base64.clone(), score: sc, kind: SearchMatchKind::App(app.clone()),
            });
        }
    }
    for f in recent {
        let sc = score_prefix_match(&f.name, &q, 0);
        if sc > 0 {
            out.push(SearchMatch { title: f.name.clone(), subtitle: f.folder.clone(), icon_key: format!("file:{}", f.path), icon_b64: f.icon_base64.clone(), score: sc - 5, kind: SearchMatchKind::File(f.clone()) });
        }
    }
    out.sort_by(|a, b| b.score.cmp(&a.score).then_with(|| a.title.cmp(&b.title)));
    out.truncate(12);
    out
}

pub fn top_search_action(query: &str, data: &FlyoutDataSnapshot) -> Option<FlyoutHitAction> {
    rank_search_matches(query, &data.pinned_apps, &data.start_apps, &data.recent_files).into_iter().next().map(|m| match m.kind {
        SearchMatchKind::App(a) => FlyoutHitAction::LaunchApp { lnk_path: a.lnk_path, target_path: a.target_path, arguments: a.arguments },
        SearchMatchKind::File(f) => FlyoutHitAction::LaunchFile(f.path),
    })
}

fn draw_item_icon(surface: &mut D2dCompositionSurface, pal: &FlyoutPalette, key: &str, b64: Option<&str>, rect: RectF, radius: f32, fallback: Option<LucideIcon>, mono: &str) {
    if b64.is_some_and(|b| surface.draw_cached_image_rounded(key, b, rect, radius).is_some()) { return; }
    if let Some(ico) = fallback { surface.draw_lucide_icon(ico, rect.inset(3.5, 3.5), pal.accent, 1.9); }
    else { surface.draw_rounded_rect(rect, radius, Some(pal.chip), None); surface.draw_text(mono, rect, &ts(10.5, true, pal.fg, TextAlign::Center, false)); }
}

pub fn render_start(
    surface: &mut D2dCompositionSurface, pal: &FlyoutPalette, ui: &FlyoutUiState,
    data: &FlyoutDataSnapshot, area: RectF, hits: &mut Vec<FlyoutHitRegion>,
) {
    let pill = RectF::new(area.x, area.y, area.w, 38.0);
    surface.draw_rounded_rect(pill, 20.0, Some(pal.card), Some((if hovered(ui, pill) { pal.accent.with_alpha(0.7) } else { pal.card_border }, 1.0)));
    surface.draw_lucide_icon(LucideIcon::Search, RectF::new(pill.x + 14.0, pill.y + 11.0, 16.0, 16.0), pal.sub, 1.9);
    surface.draw_text("Search apps, files, and settings...", RectF::new(pill.x + 38.0, pill.y, pill.w - 48.0, 38.0), &ts(12.0, false, pal.sub, TextAlign::Left, true));
    hits.push(FlyoutHitRegion { rect: pill, action: FlyoutHitAction::SwitchTarget("search"), is_slider: false });

    let pin_y = area.y + 48.0;
    surface.draw_text("Pinned", RectF::new(area.x + 2.0, pin_y, 120.0, 22.0), &ts(12.5, true, pal.fg, TextAlign::Left, false));
    let all_r = RectF::new(area.x + area.w - 86.0, pin_y, 86.0, 22.0);
    surface.draw_rounded_rect(all_r, 8.0, Some(if hovered(ui, all_r) { pal.chip_hover } else { pal.chip }), None);
    surface.draw_text("All apps", RectF::new(all_r.x + 8.0, all_r.y, 58.0, 22.0), &ts(11.0, false, pal.sub, TextAlign::Left, false));
    surface.draw_lucide_icon(LucideIcon::ChevronRight, RectF::new(all_r.x + 68.0, all_r.y + 5.0, 12.0, 12.0), pal.sub, 2.0);
    hits.push(FlyoutHitRegion { rect: all_r, action: FlyoutHitAction::SwitchTarget("search"), is_slider: false });

    let (grid_y, cw, ch) = (pin_y + 28.0, (area.w - 30.0) / 6.0, 66.0f32);
    for (idx, app) in data.pinned_apps.iter().take(18).enumerate() {
        let r = RectF::new(area.x + (idx % 6) as f32 * (cw + 6.0), grid_y + (idx / 6) as f32 * (ch + 6.0), cw, ch);
        if hovered(ui, r) { surface.draw_rounded_rect(r, 12.0, Some(pal.chip_hover), None); }
        let mono: String = app.name.chars().take(2).collect::<String>().to_uppercase();
        draw_item_icon(surface, pal, &format!("pin:{}", app.id), app.icon_base64.as_deref(), RectF::new(r.x + (r.w - 28.0) * 0.5, r.y + 8.0, 28.0, 28.0), 7.0, None, &mono);
        surface.draw_text(&app.name, RectF::new(r.x + 3.0, r.y + 42.0, r.w - 6.0, 16.0), &ts(10.5, false, pal.fg, TextAlign::Center, true));
        hits.push(FlyoutHitRegion { rect: r, action: FlyoutHitAction::LaunchApp { lnk_path: app.lnk_path.clone(), target_path: app.target_path.clone(), arguments: app.arguments.clone() }, is_slider: false });
    }

    let rec_y = grid_y + 3.0 * (ch + 6.0) + 8.0;
    surface.draw_text("Recommended", RectF::new(area.x + 2.0, rec_y, 160.0, 20.0), &ts(12.5, true, pal.fg, TextAlign::Left, false));
    let rw = (area.w - 8.0) * 0.5;
    for (idx, f) in data.recent_files.iter().take(6).enumerate() {
        let r = RectF::new(area.x + (idx % 2) as f32 * (rw + 8.0), rec_y + 24.0 + (idx / 2) as f32 * 46.0, rw, 40.0);
        surface.draw_rounded_rect(r, 11.0, Some(if hovered(ui, r) { pal.chip_hover } else { pal.card }), Some((pal.card_border, 1.0)));
        let fb = Some(if f.kind == "folder" { LucideIcon::Folder } else { LucideIcon::FileText });
        draw_item_icon(surface, pal, &format!("rec:{}", f.path), f.icon_base64.as_deref(), RectF::new(r.x + 8.0, r.y + 8.0, 24.0, 24.0), 5.0, fb, "");
        surface.draw_text(&f.name, RectF::new(r.x + 38.0, r.y + 4.0, r.w - 46.0, 16.0), &ts(11.0, true, pal.fg, TextAlign::Left, true));
        surface.draw_text(&f.folder, RectF::new(r.x + 38.0, r.y + 20.0, r.w - 46.0, 14.0), &ts(9.5, false, pal.sub, TextAlign::Left, true));
        hits.push(FlyoutHitRegion { rect: r, action: FlyoutHitAction::LaunchFile(f.path.clone()), is_slider: false });
    }

    let bar = RectF::new(area.x, area.y + area.h - 38.0, area.w, 38.0);
    surface.draw_rounded_rect(bar, 11.0, Some(pal.card), Some((pal.card_border, 1.0)));
    let btns = [
        ("Settings", LucideIcon::Settings, FlyoutHitAction::OpenWinSettings("ms-settings:")),
        ("Gili", LucideIcon::Sliders, FlyoutHitAction::OpenGiliSettings),
        ("Lock", LucideIcon::Lock, FlyoutHitAction::PowerAction("lock")),
        ("Sleep", LucideIcon::Moon, FlyoutHitAction::PowerAction("sleep")),
        (if ui.confirm_power == Some("restart") { "Confirm?" } else { "Restart" }, LucideIcon::RotateCcw, FlyoutHitAction::PowerAction("restart")),
    ];
    let bw = (bar.w - 16.0) / 5.0;
    for (i, (lbl, ico, act)) in btns.into_iter().enumerate() {
        let br = RectF::new(bar.x + 8.0 + i as f32 * bw, bar.y + 4.0, bw - 4.0, 30.0);
        let danger = lbl == "Confirm?";
        let col = if danger { pal.danger_fg } else { pal.fg };
        surface.draw_rounded_rect(br, 8.0, Some(if danger { pal.danger_bg } else if hovered(ui, br) { pal.chip_hover } else { Rgba::TRANSPARENT }), None);
        surface.draw_lucide_icon(ico, RectF::new(br.x + 8.0, br.y + 8.0, 14.0, 14.0), col, 1.9);
        surface.draw_text(lbl, RectF::new(br.x + 26.0, br.y, br.w - 30.0, 30.0), &ts(11.0, danger, col, TextAlign::Left, true));
        hits.push(FlyoutHitRegion { rect: br, action: act, is_slider: false });
    }
}

pub fn render_search(
    surface: &mut D2dCompositionSurface, pal: &FlyoutPalette, ui: &FlyoutUiState,
    data: &FlyoutDataSnapshot, area: RectF, hits: &mut Vec<FlyoutHitRegion>,
) {
    let (back_r, inp_r) = (RectF::new(area.x + area.w - 72.0, area.y, 72.0, 38.0), RectF::new(area.x, area.y, area.w - 80.0, 38.0));
    surface.draw_rounded_rect(inp_r, 19.0, Some(pal.card), Some((pal.accent, 1.2)));
    surface.draw_lucide_icon(LucideIcon::Search, RectF::new(inp_r.x + 13.0, inp_r.y + 11.0, 16.0, 16.0), pal.accent, 2.0);
    let caret = if (ui.now_ms / 530).is_multiple_of(2) && ui.search_focused { "|" } else { "" };
    let txt = if ui.search_query.is_empty() { if caret.is_empty() { "Type to search apps or files...".into() } else { caret.into() } } else { format!("{}{caret}", ui.search_query) };
    surface.draw_text(&txt, RectF::new(inp_r.x + 36.0, inp_r.y, inp_r.w - 68.0, 38.0), &ts(12.5, false, if ui.search_query.is_empty() { pal.sub } else { pal.fg }, TextAlign::Left, true));
    hits.push(FlyoutHitRegion { rect: inp_r, action: FlyoutHitAction::FocusSearch, is_slider: false });
    if !ui.search_query.is_empty() {
        let clr = RectF::new(inp_r.x + inp_r.w - 30.0, inp_r.y + 7.0, 24.0, 24.0);
        surface.draw_lucide_icon(LucideIcon::X, clr.inset(5.0, 5.0), pal.sub, 2.0);
        hits.push(FlyoutHitRegion { rect: clr, action: FlyoutHitAction::ClearSearch, is_slider: false });
    }
    surface.draw_rounded_rect(back_r, 19.0, Some(if hovered(ui, back_r) { pal.chip_hover } else { pal.chip }), Some((pal.card_border, 1.0)));
    surface.draw_lucide_icon(LucideIcon::ChevronLeft, RectF::new(back_r.x + 8.0, back_r.y + 12.0, 14.0, 14.0), pal.sub, 2.0);
    surface.draw_text("Start", RectF::new(back_r.x + 24.0, back_r.y, 40.0, 38.0), &ts(11.5, true, pal.fg, TextAlign::Left, false));
    hits.push(FlyoutHitRegion { rect: back_r, action: FlyoutHitAction::SwitchTarget("start"), is_slider: false });

    let matches = rank_search_matches(&ui.search_query, &data.pinned_apps, &data.start_apps, &data.recent_files);
    if matches.is_empty() { surface.draw_text("No matching apps or files", RectF::new(area.x, area.y + 88.0, area.w, 30.0), &ts(12.0, false, pal.sub, TextAlign::Center, false)); return; }
    for (idx, m) in matches.into_iter().take(9).enumerate() {
        let ry = area.y + 48.0 + idx as f32 * 44.0;
        if ry + 40.0 > area.y + area.h { break; }
        let (r, top) = (RectF::new(area.x, ry, area.w, 40.0), idx == 0);
        surface.draw_rounded_rect(r, 11.0, Some(if top || hovered(ui, r) { pal.accent.with_alpha(if top { 0.16 } else { 0.10 }) } else { pal.card }), Some((if top { pal.accent.with_alpha(0.45) } else { pal.card_border }, 1.0)));
        let fb = Some(if matches!(m.kind, SearchMatchKind::File(_)) { LucideIcon::FileText } else { LucideIcon::Monitor });
        draw_item_icon(surface, pal, &m.icon_key, m.icon_b64.as_deref(), RectF::new(r.x + 10.0, r.y + 8.0, 24.0, 24.0), 6.0, fb, "");
        surface.draw_text(&m.title, RectF::new(r.x + 42.0, r.y + 4.0, r.w - 104.0, 17.0), &ts(12.0, true, pal.fg, TextAlign::Left, true));
        surface.draw_text(&m.subtitle, RectF::new(r.x + 42.0, r.y + 21.0, r.w - 104.0, 14.0), &ts(10.0, false, pal.sub, TextAlign::Left, true));
        if top { surface.draw_text("Enter", RectF::new(r.x + r.w - 56.0, r.y, 46.0, 40.0), &ts(10.5, true, pal.accent, TextAlign::Right, false)); }
        let act = match m.kind {
            SearchMatchKind::App(a) => FlyoutHitAction::LaunchApp { lnk_path: a.lnk_path, target_path: a.target_path, arguments: a.arguments },
            SearchMatchKind::File(f) => FlyoutHitAction::LaunchFile(f.path),
        };
        hits.push(FlyoutHitRegion { rect: r, action: act, is_slider: false });
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn app(name: &str) -> WindowsPinnedApp {
        WindowsPinnedApp { id: name.into(), name: name.into(), target_path: "".into(), arguments: "".into(), icon_base64: None, icon_type: None, lnk_path: "".into() }
    }
    #[test]
    fn test_prefix_first_search_ranking() {
        let ranked = rank_search_matches("code", &[], &[app("My Code Notes"), app("VS Code Helper"), app("Code")], &[]);
        assert_eq!(ranked[0].title, "Code");
        assert!(ranked[0].score > ranked[1].score);
        let sub_ranked = rank_search_matches("co", &[app("Notepad"), app("Command Prompt")], &[app("Discord")], &[]);
        assert_eq!((sub_ranked[0].title.as_str(), sub_ranked[1].title.as_str()), ("Command Prompt", "Discord"));
    }
}
