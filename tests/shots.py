"""Contact sheet for the eye: shots.py OUT.png W H PIC_W t0 t1 ...   (needs build/harness.exe and Pillow)"""
import subprocess, sys
from pathlib import Path
from PIL import Image, ImageDraw
out, w, h, pic, times = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4], sys.argv[5:]
run = subprocess.run([str(Path(__file__).parent.parent / 'build/harness.exe'), 'frames', str(w), str(h), pic, *times], capture_output=True)
print(run.stderr.decode(errors='replace').strip())
if run.returncode or not run.stdout: sys.exit(1)
n, cols = len(run.stdout) // (w * h * 3), max(1, min(len(times), 1900 // w))
sheet = Image.new('RGB', (cols * w, -(-n // cols) * h))
for i in range(n):
    im = Image.frombytes('RGB', (w, h), run.stdout[i * w * h * 3:(i + 1) * w * h * 3]).transpose(Image.FLIP_TOP_BOTTOM)
    ImageDraw.Draw(im).text((4, 2), times[i], fill='yellow', stroke_width=1, stroke_fill='black')
    sheet.paste(im, (i % cols * w, i // cols * h))
sheet.save(out)
