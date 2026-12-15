"""Optional cross-reader check. Requires psd-tools, outside the editor and its build."""
from pathlib import Path
import sys
import psd_tools
from psd_tools import PSDImage


def check(path):
    psd = PSDImage.open(path)
    assert psd.size == (32, 24) and len(psd) == 1
    group = psd[0]
    assert group.is_group() and group.name == '产品' and group.blend_mode.value == b'pass'
    assert len(group) == 2 and [child.name for child in group] == ['底稿', '剪贴层']
    assert not group[0].clipping and group[1].clipping
    rendered = psd.composite(force=True)
    expected = (20, 180, 220, 65)
    assert rendered.getpixel((3, 3)) == expected
    assert all(rendered.getpixel((x, y))[3] == (65 if (x, y) == (3, 3) else 0)
               for y in range(24) for x in range(32))
    print(f"psd-tools {psd_tools.__version__}, {path.name}, single pass-through group and clipping PASS")
    print(f"Independent recomposition RGBA {expected}, all 768 alpha values PASS")


if __name__ == "__main__":
    check(Path(sys.argv[1]))
