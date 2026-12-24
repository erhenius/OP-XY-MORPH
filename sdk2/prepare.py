"""Prepare the public R31 SDK in a new directory. No OS, build, network or device access."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

HERE = Path(__file__).resolve().parent
PIN = '6a70c051a769662cd857a4bc16d0c1f31dafca32'


def verify(root):
    lock = json.loads((HERE / 'source-lock.json').read_text())
    machine = HERE / 'morphcapture'
    expected = {p for p in lock if p.startswith('morphcapture/')}
    actual = {p.relative_to(HERE).as_posix() for p in machine.rglob('*') if p.is_file()}
    if expected != actual:
        raise ValueError('Different controller file list')
    for key, digest in lock.items():
        name, path = key.split('/', 1)
        file = (root if name == 'sdk' else machine) / path
        if file.is_symlink() or hashlib.sha256(file.read_bytes()).hexdigest() != digest:
            raise ValueError('R31 source mismatch in ' + key)
    print(f'R31 source verified. {len(actual)} controller files and {len(lock)-len(actual)} SDK changes.')


def prepare(original, root):
    def git(*args):
        return subprocess.check_output(['git', '-C', str(root), *args], text=True).strip()

    if root.exists() or root.is_symlink():
        raise ValueError('Choose an unused directory for the SDK copy')
    if root.is_relative_to(original) or root.is_relative_to(HERE):
        raise ValueError('Keep the SDK copy outside the source directories')
    subprocess.run(['git', 'clone', '--no-checkout', '--no-hardlinks', '--quiet',
                    str(original), str(root)], check=True)
    git('switch', '--quiet', '--detach', PIN)
    if git('rev-parse', 'HEAD') != PIN:
        raise ValueError('SDK revision mismatch')
    patches = [str(HERE / n) for n in ('open-xy-r31.patch', 'host-tests.patch')]
    git('apply', '--index', '--check', *patches)
    git('apply', '--index', *patches)
    verify(root)
    print('Prepared SDK', root)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('upstream', type=Path, help='Local Git checkout containing the pinned revision')
    parser.add_argument('output', type=Path, help='New directory for the R31 SDK')
    args = parser.parse_args()
    prepare(args.upstream.resolve(strict=True), args.output.absolute())
