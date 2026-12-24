"""Exercise the public build recipe offline with a prepared SDK. No OS, USB or network."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build


def sha(data):
    return hashlib.sha256(data).hexdigest()


class BuildRecipe(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.profile, cls.content = build.sources(SDK)

    def test_command(self):
        help_text = subprocess.check_output(
            [sys.executable, '-B', SDK/'sdk.py', 'build', '--help'], cwd=SDK, text=True)
        args = build.build_args(SDK, Path('stock'), self.content, Path('morph-dev'),
                                SDK/'local/toolchain')
        for key in (s for s in args if str(s).startswith('--')):
            self.assertIn(key, help_text)
        self.assertEqual(args[3], 'build')
        self.assertEqual(args[args.index('--machine')+1], build.MACHINE)
        self.assertEqual(args[args.index('--profiling')+1], 'off')
        self.assertNotIn('--overwrite', args)
        self.assertNotIn('device', args)

    def test_runtime(self):
        with tempfile.TemporaryDirectory() as work:
            archive = Path(work)/'tools.zip'
            data = b'fixture'
            with zipfile.ZipFile(archive, 'w') as z:
                z.writestr('folder/lib/test.a', data)
                z.writestr('unrelated', b'ignore')
            record = {'folder': 'folder', 'sha256': build.digest(archive)}
            self.assertEqual(build.unpack_runtime(archive, record, 'lib/test.a', sha(data)), data)
            for meta, name, expected in [(record, 'missing', sha(data)),
                                          (record, 'lib/test.a', sha(b'wrong')),
                                          (dict(record, sha256=''), 'lib/test.a', sha(data))]:
                with self.assertRaises(ValueError):
                    build.unpack_runtime(archive, meta, name, expected)

    def test_input_guards(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work).resolve()
            out = root/'morph-dev'
            self.assertEqual(build.output_path(out, SDK), out)
            for bad in (root/'wrong', SDK/'morph-dev', build.HERE/'morph-dev'):
                with self.assertRaises(ValueError):
                    build.output_path(bad, SDK)
            fake = root/'wrong-input'
            fake.write_text('fixture')
            proc = subprocess.run([sys.executable, '-IB', build.HERE/'build.py', SDK,
                                   '--stock-os', fake, '--out', out],
                                  capture_output=True, text=True)
            self.assertNotEqual(proc.returncode, 0)
            self.assertIn('Expected the original', proc.stderr)
            self.assertFalse(out.exists())
            out.mkdir()
            with self.assertRaises(ValueError):
                build.output_path(out, SDK)

    def test_result(self):
        with tempfile.TemporaryDirectory() as work:
            out = Path(work)
            (out/'candidate').mkdir()
            data = b'synthetic test data'
            image = out/'candidate/os.ldr'
            image.write_bytes(data)
            manifest = dict(layout=json.loads(build.LAYOUT.read_text())['machines'],
                            files={'candidate/os.ldr': sha(data)})
            (out/'manifest.json').write_text(json.dumps(manifest))
            report = dict(os_sha256=sha(data), fresh_source_rebuild_matches=True,
                          original_entry_preserved=True, profiling=False)
            result = out/'verification.json'
            result.write_text(json.dumps(report))
            with unittest.mock.patch('builtins.print'):
                build.verify_result(out)
            image.write_bytes(b'changed')
            with self.assertRaises(ValueError):
                build.verify_result(out)
            image.write_bytes(data)
            result.write_text(json.dumps(dict(report, fresh_source_rebuild_matches=False)))
            with self.assertRaises(ValueError):
                build.verify_result(out)


if __name__ == '__main__':
    import unittest.mock
    SDK = Path(sys.argv.pop(1)).resolve(strict=True)
    unittest.main()
