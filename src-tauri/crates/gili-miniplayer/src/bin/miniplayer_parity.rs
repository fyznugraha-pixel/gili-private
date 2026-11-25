use gili_core::color::RgbaColor;
use gili_miniplayer::model::{MiniPlayerMode, MiniPlayerState};
use gili_miniplayer::renderer::paint_miniplayer;
use gili_native_gfx::{render_to_png, GfxDevice};
use std::path::Path;

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() < 3 {
        eprintln!("Usage: miniplayer_parity <target> <out.png>");
        std::process::exit(2);
    }
    let target = args[1].as_str();
    let out_path = Path::new(&args[2]);

    let dev = GfxDevice::new().expect("Failed to initialize GfxDevice");

    let (w, h, state) = match target {
        "miniplayer-bar" => (440, 110, MiniPlayerState::parity_fixture(MiniPlayerMode::Bar, false)),
        "miniplayer-bar-hover" => (440, 150, MiniPlayerState::parity_fixture(MiniPlayerMode::Bar, true)),
        "miniplayer-card" => (420, 320, MiniPlayerState::parity_fixture(MiniPlayerMode::Card, false)),
        "miniplayer-card-hover" => (420, 356, MiniPlayerState::parity_fixture(MiniPlayerMode::Card, true)),
        other => {
            eprintln!("Unknown miniplayer parity target: {other}");
            std::process::exit(2);
        }
    };

    if let Err(err) = render_to_png(
        &dev,
        w,
        h,
        |c, lw, lh| {
            let _ = paint_miniplayer(c, lw, lh, &state, Some(RgbaColor::BLACK));
        },
        out_path,
    ) {
        eprintln!("Render error: {err}");
        std::process::exit(1);
    }
    println!("Wrote native miniplayer snapshot: {}", out_path.display());
}
