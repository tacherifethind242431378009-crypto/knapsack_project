import sys
from pathlib import Path
import fitz  # PyMuPDF


def convert(svg_path, fmt="png", scale=1.0, white_bg=False):
    svg_path = Path(svg_path)
    out_path = svg_path.with_suffix("." + fmt)

    doc = fitz.open(str(svg_path))
    page = doc[0]

    # PNG keeps transparency unless white_bg is set. JPG always has a white background.
    use_alpha = (fmt == "png") and not white_bg
    pix = page.get_pixmap(matrix=fitz.Matrix(scale, scale), alpha=use_alpha)
    pix.save(str(out_path))

    print(f"OK: {svg_path.name} -> {out_path.name} ({pix.width}x{pix.height})")
    doc.close()


def main():
    if len(sys.argv) < 2:
        print("Usage: python svg.py <file.svg | folder> [png|jpg] [scale] [white]")
        print("Examples:")
        print("  python svg.py drawing.svg png 3")
        print("  python svg.py . jpg 2")
        print("  python svg.py . png 3 white   (white background instead of transparent)")
        return

    target = Path(sys.argv[1])
    fmt = sys.argv[2].lower() if len(sys.argv) > 2 else "png"
    if fmt == "jpeg":
        fmt = "jpg"
    scale = float(sys.argv[3]) if len(sys.argv) > 3 else 1.0
    white_bg = len(sys.argv) > 4 and sys.argv[4].lower() == "white"

    files = sorted(target.glob("*.svg")) if target.is_dir() else [target]
    if not files:
        print("No SVG files found.")
        return

    for f in files:
        try:
            convert(f, fmt, scale, white_bg)
        except Exception as e:
            print(f"FAILED: {f.name} -> {e}")


if __name__ == "__main__":
    main()