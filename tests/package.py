"""Produce local release archives from an already verified Windows build."""
import argparse
import hashlib
from pathlib import Path
import subprocess
from zipfile import ZIP_DEFLATED, ZipFile


ROOT = Path(__file__).resolve().parents[1]
VERSION = '2.5.0'


def source_files():
    names = subprocess.check_output(['git', '-C', str(ROOT), 'ls-files', '-z',
                                    '--cached', '--others', '--exclude-standard'])
    for name in sorted(set(names.decode('utf-8').split('\0')) - {''}):
        path = ROOT / name
        if path.is_file() and not path.is_symlink():
            yield path, name


def make_archive(directory, filename, members):
    path = directory / filename
    with ZipFile(path, 'x', ZIP_DEFLATED, compresslevel=6) as archive:
        for source, name in members:
            archive.write(source, name)
    with ZipFile(path) as archive:
        if archive.testzip() is not None:
            raise RuntimeError(path.name)
    return path


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument('output', type=Path)
    cli.add_argument('fixtures', type=Path, help='Extracted 2.0.0 public practice assets')
    cli.add_argument('verification', type=Path)
    cli.add_argument('extended', type=Path)
    cli.add_argument('--evidence', type=Path,
                     help='Directory containing verification records for this build and its baseline')
    args = cli.parse_args()
    for run, result in (("test", "results.txt"), ("ui", "ui-test.txt"), ("review", "review.txt"),
                        ("studio", "studio.txt"), ("commercial", "commercial.txt")):
        if (args.verification / run / result).read_text(encoding="utf8").splitlines()[-1] != "PASS":
            raise RuntimeError(f"Missing PASS: {run}")
    for case in ("formats", "Canon", "Nikon"):
        if (args.extended / case / "studio.txt").read_text(encoding="utf8").splitlines()[-1] != "PASS":
            raise RuntimeError(f"Missing PASS: extended/{case}")
    args.output.mkdir()
    portable = [(ROOT / 'build/Editor.exe', '图像编辑器.exe'),
                (ROOT / 'docs/offline.html', '快速上手.html'),
                (ROOT / 'docs/release-notes.md', '发行说明.md'),
                (ROOT / 'docs/compatibility.md', '兼容性矩阵.md')]
    for name in ('光影练习.rxp', '晚风入画.psd'):
        portable.append((args.fixtures / name, name))
    for path in (ROOT / 'docs/images').glob('*.png'):
        portable.append((path, f'images/{path.name}'))
    for path in (ROOT / 'third_party/licenses').iterdir():
        portable.append((path, '第三方许可/' + path.name))
    portable.append((ROOT / 'third_party/upstream/rawsrc.zip', '第三方许可/rawsrc.zip'))
    skill = [(path, name.removeprefix("skills/")) for path, name in source_files()
             if name.startswith("skills/rx-ps/")]
    source = [(path, f'Rx-PS-{VERSION}/{name}') for path, name in source_files()]
    verification = []
    for case, names in {'test': ['results.txt'], 'ui': ['ui-test.txt'], 'review': ['review.txt'],
                        'studio': ['studio.txt'], 'perf': ['timings.csv'],
                        'guide': ['standard.png', 'design.png', 'live-text.png', 'looks.png', 'perspective.png'],
                        'commercial': ['commercial.txt']}.items():
        verification.extend((args.verification / case / n, f'{case}/{n}') for n in names)
    verification.append((args.extended / 'extended-input-sha256.txt', 'extended/input-sha256.txt'))
    for case in ('formats', 'Canon', 'Nikon'):
        verification.append((args.extended / case / 'studio.txt', f'extended/{case}.txt'))
    for path in sorted((args.verification / 'commercial').glob('*.psd')):
        verification.append((path, f'commercial/fixtures/{path.name}'))
    for name in ('live.rxp', 'smart-look.rxp', 'smart-expanded.rxp', 'paragraph.rxp', 'clipping.rxp', 'clipping.png', 'exposure.rxp', 'exposure.png',
                 'exposure-float.tif', 'design.rxp', 'spacing.rxp', 'clip-alpha.tif', 'hidden-alpha.tif', 'from-template.rxp', 'workflow.rxpt'):
        verification.append((args.verification / 'commercial' / name, 'commercial/fixtures/' + name))
    for name in ('styled.rxp','styled.png','edge.png','mixed.rxp', 'inline-type.png', 'photo-object.png', 'design-object.png', 'progressive.png'):
        verification.append((args.verification / 'commercial' / name, 'commercial/fixtures/' + name))
    verification.append((ROOT / 'tests/psd_fixtures.py', 'commercial/psd_fixtures.py'))
    verification.append((ROOT / 'tests/independent_psd.py', 'commercial/independent_psd.py'))
    verification.append((ROOT / 'tests/compare_interactions.py', 'compare_interactions.py'))
    verification.append((ROOT / 'docs/verification.md', 'verification.md'))
    verification.append((ROOT / 'docs/experience-audit.md', 'experience-audit.md'))
    for name in ('paragraph-style.png','edge-preview.png','search.png','light.png','commercial-looks.png','photo.png','mixed-text.png'):
        verification.append((args.verification / 'guide' / name, 'guide/' + name))
    verification.append((ROOT / 'docs/compatibility.md', 'compatibility.md'))
    if args.evidence:
        for path in sorted(args.evidence.iterdir()):
            if path.is_file() and path.suffix in {'.txt', '.csv'}:
                verification.append((path, f'packaging/{path.name}'))
    products = [make_archive(args.output, f'Rx-PS-{VERSION}-{suffix}.zip', files)
                for suffix, files in (('Windows-x64', portable), ('Source', source), ('Skill', skill), ('Tests', verification))]
    with (args.output / 'SHA256SUMS.txt').open('x', encoding='ascii') as hashes:
        for path in products:
            digest = hashlib.sha256(path.read_bytes()).hexdigest()
            hashes.write(f'{digest}  {path.name}\n')
    for path in products:
        print(f'{path.name}  {path.stat().st_size:,} bytes')


if __name__ == '__main__':
    main()
