import requests
from PIL import Image
import numpy as np
import io
import cairosvg
import os
import time


OUTPUT_SIZE = (120, 120)

# 🔥 DIRECTLY OUTPUT INTO YOUR PLATFORMIO PROJECT
OUTPUT_DIR = r"C:\Users\belso\Documents\PlatformIO\Projects\LilyGo-EPD47-esp32s3\examples\Brighton\demo\logos"

teams = {
    "arsenal": "https://upload.wikimedia.org/wikipedia/en/5/53/Arsenal_FC.svg",
    "aston_villa": "https://upload.wikimedia.org/wikipedia/en/9/9a/Aston_Villa_FC_new_crest.svg",
    "bournemouth": "https://upload.wikimedia.org/wikipedia/en/e/e5/AFC_Bournemouth_%282013%29.svg",
    "brentford": "https://upload.wikimedia.org/wikipedia/en/2/2a/Brentford_FC_crest.svg",
    "brighton": "https://upload.wikimedia.org/wikipedia/en/f/fd/Brighton_%26_Hove_Albion_logo.svg",
    "burnley": "https://upload.wikimedia.org/wikipedia/en/6/6d/Burnley_FC_Logo.svg",
    "chelsea": "https://upload.wikimedia.org/wikipedia/en/c/cc/Chelsea_FC.svg",
    "crystal_palace": "https://upload.wikimedia.org/wikipedia/en/a/a2/Crystal_Palace_FC_logo_%282022%29.svg",
    "everton": "https://upload.wikimedia.org/wikipedia/en/7/7c/Everton_FC_logo.svg",
    "fulham": "https://upload.wikimedia.org/wikipedia/en/e/eb/Fulham_FC_%28shield%29.svg",
    "leeds": "https://upload.wikimedia.org/wikipedia/en/5/54/Leeds_United_F.C._logo.svg",
    "liverpool": "https://upload.wikimedia.org/wikipedia/en/0/0c/Liverpool_FC.svg",
    "luton": "https://upload.wikimedia.org/wikipedia/en/9/9d/Luton_Town_logo.svg",
    "man_city": "https://upload.wikimedia.org/wikipedia/en/e/eb/Manchester_City_FC_badge.svg",
    "man_utd": "https://upload.wikimedia.org/wikipedia/en/7/7a/Manchester_United_FC_crest.svg",
    "newcastle": "https://upload.wikimedia.org/wikipedia/en/5/56/Newcastle_United_Logo.svg",
    "nottingham_forest": "https://upload.wikimedia.org/wikipedia/en/e/e5/Nottingham_Forest_F.C._logo.svg",
    "sheffield_utd": "https://upload.wikimedia.org/wikipedia/en/9/9c/Sheffield_United_FC_logo.svg",
    "tottenham": "https://upload.wikimedia.org/wikipedia/en/b/b4/Tottenham_Hotspur.svg",
    "west_ham": "https://upload.wikimedia.org/wikipedia/en/c/c2/West_Ham_United_FC_logo.svg",
    "wolves": "https://upload.wikimedia.org/wikipedia/en/f/fc/Wolverhampton_Wanderers.svg"
}

os.makedirs(OUTPUT_DIR, exist_ok=True)

def load_image(url):

    headers = {
        "User-Agent": "Mozilla/5.0"
    }

    r = requests.get(url, headers=headers)

    r.raise_for_status()

    if url.endswith(".svg"):

        png_data = cairosvg.svg2png(bytestring=r.content)

        return Image.open(io.BytesIO(png_data)).convert("RGBA")

    return Image.open(io.BytesIO(r.content)).convert("RGBA")


def process_image(img):

    img = img.convert("RGBA")

    # White background for transparency
    bg = Image.new("RGBA", img.size, (255, 255, 255))
    img = Image.alpha_composite(bg, img)

    img = img.convert("L")

    # Resize
    img = img.resize(OUTPUT_SIZE, Image.LANCZOS)

    # Convert to numpy
    arr = np.array(img)

    # Convert 0-255 -> 0-15 (4-bit grayscale)
    arr = (arr / 16).astype(np.uint8)

    return arr

def pack_4bit(arr):

    h, w = arr.shape
    packed = []

    for y in range(h):

        for x in range(0, w, 2):

            p1 = arr[y][x] & 0x0F

            if x + 1 < w:
                p2 = arr[y][x + 1] & 0x0F
            else:
                p2 = 0

            packed.append((p1 << 4) | p2)

    return packed

def write_header(data, width, height, name):

    path = os.path.join(OUTPUT_DIR, f"{name}.h")

    with open(path, "w") as f:

        f.write("#pragma once\n\n")

        f.write(f"#define {name.upper()}_WIDTH {width}\n")
        f.write(f"#define {name.upper()}_HEIGHT {height}\n\n")

        f.write(f"const uint8_t {name}[] = {{\n")

        for i, b in enumerate(data):

            if i % 16 == 0:
                f.write("    ")

            f.write(f"0x{b:02X}, ")

            if i % 16 == 15:
                f.write("\n")

        f.write("\n};\n")

for name, url in teams.items():

    print(f"Processing {name}...")

    try:
        img = load_image(url)

        arr = process_image(img)

        packed = pack_4bit(arr)

        write_header(
            packed,
            OUTPUT_SIZE[0],
            OUTPUT_SIZE[1],
            name
        )

        print(f"✓ {name}")

    except Exception as e:
        print(f"✗ {name}: {e}")

    time.sleep(5)

print("\nAll logos generated.")