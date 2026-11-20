use super::{
    mutate_state, next_item_id, ClipboardWidgetItem, NotificationWidgetItem, WidgetStateSnapshot,
};

const MAX_CLIPBOARD_ITEMS: usize = 50;
const MAX_NOTIFICATION_ITEMS: usize = 100;

fn trim_clipboard(list: &mut Vec<ClipboardWidgetItem>) {
    while list.len() > MAX_CLIPBOARD_ITEMS {
        if let Some(pos) = list.iter().rposition(|c| !c.pinned) {
            list.remove(pos);
        } else {
            list.pop();
        }
    }
}

pub fn ingest_clipboard_text(text: &str) -> WidgetStateSnapshot {
    if text.trim().is_empty() {
        return super::get_widget_state_snapshot();
    }
    let normalized = text.to_string();
    mutate_state(true, true, |state, ts| {
        let mut was_pinned = false;
        if let Some(pos) = state
            .clipboard
            .iter()
            .position(|c| c.kind == "text" && c.text == normalized)
        {
            was_pinned = state.clipboard[pos].pinned;
            state.clipboard.remove(pos);
        }
        state.clipboard.insert(
            0,
            ClipboardWidgetItem {
                id: next_item_id("clip", ts),
                kind: "text".to_string(),
                text: normalized,
                image_path: None,
                width: None,
                height: None,
                pinned: was_pinned,
                timestamp_ms: ts,
            },
        );
        trim_clipboard(&mut state.clipboard);
        state.clone()
    })
}

pub fn ingest_clipboard_image(
    image_path: &str,
    width: u32,
    height: u32,
    ocr_text: Option<&str>,
) -> WidgetStateSnapshot {
    if image_path.trim().is_empty() {
        return super::get_widget_state_snapshot();
    }
    mutate_state(true, true, |state, ts| {
        state.clipboard.insert(
            0,
            ClipboardWidgetItem {
                id: next_item_id("clip_img", ts),
                kind: "image".to_string(),
                text: ocr_text.unwrap_or("").to_string(),
                image_path: Some(image_path.to_string()),
                width: Some(width),
                height: Some(height),
                pinned: false,
                timestamp_ms: ts,
            },
        );
        trim_clipboard(&mut state.clipboard);
        state.clone()
    })
}

pub fn ingest_os_notification(
    title: &str,
    body: &str,
    category: &str,
    app_name: &str,
) -> WidgetStateSnapshot {
    if title.trim().is_empty() && body.trim().is_empty() {
        return super::get_widget_state_snapshot();
    }
    mutate_state(true, true, |state, ts| {
        state.notifications.insert(
            0,
            NotificationWidgetItem {
                id: next_item_id("notif", ts),
                title: title.to_string(),
                body: body.to_string(),
                category: category.to_string(),
                app_name: app_name.to_string(),
                timestamp_ms: ts,
                read: false,
            },
        );
        if state.notifications.len() > MAX_NOTIFICATION_ITEMS {
            state.notifications.truncate(MAX_NOTIFICATION_ITEMS);
        }
        state.clone()
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_clipboard_dedup_and_notification_ingest() {
        let _g = super::super::TEST_GUARD.lock().unwrap();
        super::super::reset_state_for_test();

        let s = ingest_clipboard_text("hello world");
        assert_eq!(s.clipboard.len(), 1);
        let id = s.clipboard[0].id.clone();
        super::super::mutations::toggle_pin_clipboard(&id);

        ingest_clipboard_text("second item");
        let s = ingest_clipboard_text("hello world");
        assert_eq!(s.clipboard.len(), 2);
        assert_eq!(s.clipboard[0].text, "hello world");
        assert!(s.clipboard[0].pinned);

        let s = ingest_clipboard_image("C:\\temp\\shot.png", 120, 80, Some("ocr"));
        assert_eq!(s.clipboard[0].kind, "image");
        assert_eq!(s.clipboard[0].width, Some(120));

        let s = ingest_os_notification("Gene", "Check list", "message", "WhatsApp");
        assert_eq!(s.notifications.len(), 1);
        assert!(!s.notifications[0].read);
    }
}
