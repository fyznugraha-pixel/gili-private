use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Language {
    #[default]
    En,
    Id,
}

impl Language {
    pub fn is_id(self) -> bool {
        matches!(self, Language::Id)
    }
}

/// weekday: 0 = Sunday .. 6 = Saturday
pub fn weekday_long(weekday: u8, lang: Language) -> &'static str {
    const EN: [&str; 7] = [
        "Sunday",
        "Monday",
        "Tuesday",
        "Wednesday",
        "Thursday",
        "Friday",
        "Saturday",
    ];
    const ID: [&str; 7] = [
        "Minggu",
        "Senin",
        "Selasa",
        "Rabu",
        "Kamis",
        "Jumat",
        "Sabtu",
    ];
    let idx = (weekday as usize) % 7;
    if lang.is_id() { ID[idx] } else { EN[idx] }
}

/// weekday: 0 = Sunday .. 6 = Saturday
pub fn weekday_short_upper(weekday: u8, lang: Language) -> &'static str {
    const EN: [&str; 7] = ["SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"];
    const ID: [&str; 7] = ["MIN", "SEN", "SEL", "RAB", "KAM", "JUM", "SAB"];
    let idx = (weekday as usize) % 7;
    if lang.is_id() { ID[idx] } else { EN[idx] }
}

/// month: 1 = January .. 12 = December
pub fn month_long(month: u8, lang: Language) -> &'static str {
    const EN: [&str; 12] = [
        "January",
        "February",
        "March",
        "April",
        "May",
        "June",
        "July",
        "August",
        "September",
        "October",
        "November",
        "December",
    ];
    const ID: [&str; 12] = [
        "Januari",
        "Februari",
        "Maret",
        "April",
        "Mei",
        "Juni",
        "Juli",
        "Agustus",
        "September",
        "Oktober",
        "November",
        "Desember",
    ];
    let idx = month.saturating_sub(1).min(11) as usize;
    if lang.is_id() { ID[idx] } else { EN[idx] }
}

/// month: 1 = January .. 12 = December
pub fn month_short(month: u8, lang: Language) -> &'static str {
    const EN: [&str; 12] = [
        "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
    ];
    const ID: [&str; 12] = [
        "Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des",
    ];
    let idx = month.saturating_sub(1).min(11) as usize;
    if lang.is_id() { ID[idx] } else { EN[idx] }
}

pub fn describe_weather_code(code: i32, lang: Language) -> &'static str {
    let is_id = lang.is_id();
    if code == 0 {
        return if is_id { "Cerah" } else { "Clear Sky" };
    }
    if (1..=3).contains(&code) {
        return if is_id { "Berawan" } else { "Partly Cloudy" };
    }
    if code == 45 || code == 48 {
        return if is_id { "Berkabut" } else { "Foggy" };
    }
    if (51..=67).contains(&code) {
        return if is_id { "Hujan Ringan" } else { "Rain" };
    }
    if (71..=77).contains(&code) {
        return if is_id { "Salju" } else { "Snow" };
    }
    if (80..=82).contains(&code) {
        return if is_id { "Hujan Deras" } else { "Showers" };
    }
    if code >= 95 {
        return if is_id { "Badai Petir" } else { "Thunderstorm" };
    }
    if is_id { "Cerah Berawan" } else { "Fair" }
}
