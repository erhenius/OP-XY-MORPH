"""Public recipe, source integrity and failure cases. No OS, device or compiler download."""
from pathlib import Path
import tempfile
import shutil
import sys
import subprocess as sp
import unittest

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE))
import build


class Builder(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.root = Path(cls.temp.name).resolve()
        cls.sdk, cls.machines, cls.content, cls.layout, cls.assets = build.unpack(cls.root)

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def test_command(self):
        import verify_rc3
        self.assertTrue(callable(verify_rc3.report))
        cmd = build.build_args(self.sdk, self.machines, self.content, self.root/'tools',
                               self.root/'stock.ldr', self.root/'rc3-dev')
        self.assertEqual(cmd.count('--machine'), 5)
        self.assertEqual(cmd[cmd.index('--memory')+1], 'full')
        self.assertEqual(cmd[cmd.index('--profiling')+1], 'off')
        self.assertNotIn('--overwrite', cmd)
        self.assertEqual(cmd[cmd.index('--layout')+1], HERE/'layout.json')
        help_text = sp.check_output(cmd[:4]+['--help'], cwd=self.sdk, text=True)
        for flag in cmd[4:]:
            if str(flag).startswith('--'):
                self.assertIn(flag, help_text)
        self.assertIn('content/op1_factory.json', self.assets)
        self.assertIn('content/display/morphcapture.svg', self.assets)
        self.assertEqual(self.layout['morphcapture'], {'engine':68, 'page':228})

    def test_private_paths(self):
        for path in (HERE/'candidate', self.root, self.root/'never-created'/'result'):
            with self.assertRaises(ValueError):
                build.destination(path)
        repo = self.root/'checkout'
        (repo/'.git').mkdir(parents=True)
        with self.assertRaises(ValueError):
            build.destination(repo/'result')
        target = self.root/'new output'
        self.assertEqual(build.destination(target),target)
        self.assertFalse(target.exists())

    def test_wrong_input_before_compiler(self):
        bad = self.root/'invalid.ldr'
        bad.write_bytes(bytes(2373336))
        output = self.root/'rejected'
        result = sp.run([sys.executable,'-IB',HERE/'build.py','--stock-os',bad,'--out',output,
                         '--compiler',self.root/'missing'], text=True, capture_output=True)
        self.assertNotEqual(result.returncode,0)
        self.assertIn('original OP-XY OS 1.2.1', result.stderr)
        self.assertFalse(output.exists())

    def test_damaged_source(self):
        copy = self.root/'inputs'
        shutil.copytree(HERE,copy)
        build.verify_files(copy)
        with (copy/'rc3-sources.zip').open('ab') as stream:
            stream.write(b'changed')
        with self.assertRaisesRegex(ValueError,'rc3-sources'):
            build.verify_files(copy)

    def test_wrong_image_and_content(self):
        with self.assertRaisesRegex(ValueError,'content'):
            build.validate({}, self.assets, 'linux-x86_64')
        with self.assertRaisesRegex(ValueError,'differs'):
            build.validate(dict(self.assets, **{'os.ldr':b'wrong'}),self.assets,'linux-x86_64')


if __name__ == '__main__':
    unittest.main()
