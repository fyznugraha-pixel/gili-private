use super::calculators::effective_pomodoro_remaining_sec;
use super::{
    mutate_state, next_item_id, MiniNoteWidgetItem, PomodoroWidgetState, ShelfFileWidgetItem,
    TodoWidgetItem, WidgetStateSnapshot,
};

fn apply(f: impl FnOnce(&mut WidgetStateSnapshot, u64)) -> WidgetStateSnapshot {
    mutate_state(true, true, |state, ts| {
        f(state, ts);
        state.clone()
    })
}

fn mode_duration_sec(p: &PomodoroWidgetState, mode: &str) -> u32 {
    match mode {
        "short_break" => p.short_break_minutes.max(1) * 60,
        "long_break" => p.long_break_minutes.max(1) * 60,
        _ => p.focus_minutes.max(1) * 60,
    }
}

pub fn pomodoro_control(action: &str) -> WidgetStateSnapshot {
    apply(|state, ts| {
        let p = &mut state.pomodoro;
        match action {
            "toggle" if p.running => {
                p.remaining_sec = effective_pomodoro_remaining_sec(p, ts);
                p.running = false;
                p.last_tick_ms = 0;
            }
            "toggle" => {
                if p.remaining_sec == 0 {
                    p.remaining_sec = mode_duration_sec(p, &p.mode);
                }
                p.running = true;
                p.last_tick_ms = ts;
            }
            "reset" => {
                p.running = false;
                p.last_tick_ms = 0;
                p.remaining_sec = mode_duration_sec(p, &p.mode);
            }
            "skip" => {
                let cycle = p.sessions_per_cycle.max(1);
                p.mode = if p.mode == "focus" {
                    if (p.completed_sessions + 1) % cycle == 0 { "long_break" } else { "short_break" }
                } else {
                    "focus"
                }.to_string();
                p.running = false;
                p.last_tick_ms = 0;
                p.remaining_sec = mode_duration_sec(p, &p.mode);
            }
            "mode:focus" | "mode:short_break" | "mode:long_break" => {
                p.mode = action[5..].to_string();
                p.running = false;
                p.last_tick_ms = 0;
                p.remaining_sec = mode_duration_sec(p, &p.mode);
            }
            _ => {}
        }
    })
}

pub fn toggle_todo(id: &str) -> WidgetStateSnapshot {
    apply(|s, _| if let Some(t) = s.todos.iter_mut().find(|t| t.id == id) { t.completed = !t.completed; })
}

pub fn add_todo(text: &str, due_at_ms: Option<u64>) -> WidgetStateSnapshot {
    let trimmed = text.trim();
    if trimmed.is_empty() { return super::get_widget_state_snapshot(); }
    let text_owned = trimmed.to_string();
    apply(|s, ts| s.todos.insert(0, TodoWidgetItem {
        id: next_item_id("todo", ts), text: text_owned, completed: false, created_at_ms: ts, due_at_ms,
    }))
}

pub fn delete_todo(id: &str) -> WidgetStateSnapshot { apply(|s, _| s.todos.retain(|t| t.id != id)) }

pub fn log_water_delta(delta_ml: i32) -> WidgetStateSnapshot {
    apply(|s, ts| {
        s.water.consumed_ml = (s.water.consumed_ml as i32 + delta_ml).clamp(0, 20_000) as u32;
        if delta_ml > 0 { s.water.last_drink_ms = ts; }
    })
}

pub fn toggle_prayer_completed(prayer_id: &str) -> WidgetStateSnapshot {
    apply(|s, _| {
        let list = &mut s.prayer.completed_prayers;
        if let Some(i) = list.iter().position(|p| p == prayer_id) { list.remove(i); } else { list.push(prayer_id.to_string()); }
    })
}

pub fn upsert_note(id: Option<&str>, title: &str, content: &str, color: Option<&str>) -> WidgetStateSnapshot {
    apply(|s, ts| {
        if let Some(existing) = id.filter(|v| !v.is_empty()).and_then(|v| s.notes.iter_mut().find(|n| n.id == v)) {
            existing.title = title.to_string();
            existing.content = content.to_string();
            if let Some(c) = color { existing.color = c.to_string(); }
            existing.updated_at_ms = ts;
            return;
        }
        s.notes.insert(0, MiniNoteWidgetItem {
            id: next_item_id("note", ts), title: title.to_string(), content: content.to_string(),
            color: color.unwrap_or("blue").to_string(), pinned: false, updated_at_ms: ts,
        });
    })
}

pub fn delete_note(id: &str) -> WidgetStateSnapshot { apply(|s, _| s.notes.retain(|n| n.id != id)) }

pub fn cycle_note_color(id: &str) -> WidgetStateSnapshot {
    apply(|s, ts| if let Some(note) = s.notes.iter_mut().find(|n| n.id == id) {
        note.color = match note.color.as_str() { "blue" => "mint", "mint" => "amber", "amber" => "coral", _ => "blue" }.to_string();
        note.updated_at_ms = ts;
    })
}

pub fn add_shelf_files(files: Vec<ShelfFileWidgetItem>) -> WidgetStateSnapshot {
    apply(|s, ts| for mut f in files {
        if s.shelf_files.iter().any(|e| e.path.eq_ignore_ascii_case(&f.path)) { continue; }
        if f.id.is_empty() { f.id = next_item_id("shelf", ts); }
        if f.added_at_ms == 0 { f.added_at_ms = ts; }
        s.shelf_files.insert(0, f);
    })
}

pub fn remove_shelf_file(id: &str) -> WidgetStateSnapshot { apply(|s, _| s.shelf_files.retain(|f| f.id != id)) }
pub fn clear_shelf_files() -> WidgetStateSnapshot { apply(|s, _| s.shelf_files.clear()) }

pub fn toggle_pin_clipboard(id: &str) -> WidgetStateSnapshot {
    apply(|s, _| if let Some(c) = s.clipboard.iter_mut().find(|c| c.id == id) { c.pinned = !c.pinned; })
}

pub fn delete_clipboard_item(id: &str) -> WidgetStateSnapshot { apply(|s, _| s.clipboard.retain(|c| c.id != id)) }
pub fn clear_clipboard() -> WidgetStateSnapshot { apply(|s, _| s.clipboard.retain(|c| c.pinned)) }
pub fn mark_all_notifications_read() -> WidgetStateSnapshot { apply(|s, _| for n in &mut s.notifications { n.read = true; }) }
pub fn clear_notifications() -> WidgetStateSnapshot { apply(|s, _| s.notifications.clear()) }

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_mutations_core_flows() {
        let _g = super::super::TEST_GUARD.lock().unwrap();
        super::super::reset_state_for_test();

        let s = pomodoro_control("mode:short_break");
        assert_eq!(s.pomodoro.mode, "short_break");
        assert_eq!(s.pomodoro.remaining_sec, 300);

        let s = add_todo("Buy milk", None);
        let id = s.todos[0].id.clone();
        assert!(toggle_todo(&id).todos[0].completed);
        assert!(delete_todo(&id).todos.is_empty());

        assert_eq!(log_water_delta(250).water.consumed_ml, 250);
        assert_eq!(log_water_delta(-500).water.consumed_ml, 0);

        assert_eq!(toggle_prayer_completed("Fajr").prayer.completed_prayers, vec!["Fajr"]);
        assert!(toggle_prayer_completed("Fajr").prayer.completed_prayers.is_empty());

        let s = upsert_note(None, "T", "Body", None);
        let nid = s.notes[0].id.clone();
        assert_eq!(cycle_note_color(&nid).notes[0].color, "mint");
        assert!(delete_note(&nid).notes.is_empty());
    }
}
