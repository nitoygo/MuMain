#!/usr/bin/env python3
"""check_model_index_literals.py against throwaway source trees."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent / "check_model_index_literals.py"
CODE = ("b->TransformPosition(o->BoneTransform[20], p, q, true); // BoneTransform[3]\n"
        "b->RenderMesh(2, RENDER_TEXTURE, a, 2);\n"
        "b->RenderMesh(mesh, RENDER_TEXTURE, a, 2);\n"
        "o->LinkBone = 7;\n"
        'Log("Bones[4]");\n')


class CheckModelIndexLiteralsTests(unittest.TestCase):
    def run_check(self, baseline, *options):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root, "src", "source", "Draw.cpp")
            path.parent.mkdir(parents=True)
            path.write_text(CODE, encoding="utf-8")
            Path(root, "tests").mkdir()
            baseline_file = Path(root, "tests", "check_model_index_literals_baseline.txt")
            baseline_file.write_text(baseline, encoding="utf-8")
            result = subprocess.run([sys.executable, str(SCRIPT), root, *options], capture_output=True, text=True)
            result.baseline = baseline_file.read_text(encoding="utf-8")
            return result

    def test_numbers_in_code_are_counted_and_comments_and_strings_are_not(self):
        result = self.run_check("", "--update")
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("src/source/Draw.cpp\tbone\t1\n", result.baseline)
        self.assertIn("src/source/Draw.cpp\tmesh\t1\n", result.baseline)
        self.assertIn("src/source/Draw.cpp\tlink bone\t1\n", result.baseline)

    def test_more_numbers_than_the_baseline_fail(self):
        result = self.run_check("src/source/Draw.cpp\tbone\t1\nsrc/source/Draw.cpp\tlink bone\t1\n")
        self.assertEqual(result.returncode, 1)
        self.assertIn("Draw.cpp: 1 mesh number(s), 0 allowed", result.stdout)

    def test_fewer_numbers_than_the_baseline_fail_until_it_is_lowered(self):
        result = self.run_check("src/source/Draw.cpp\tbone\t2\nsrc/source/Draw.cpp\tmesh\t1\n"
                                "src/source/Draw.cpp\tlink bone\t1\n")
        self.assertEqual(result.returncode, 1)
        self.assertIn("the baseline still allows 2", result.stdout)


if __name__ == "__main__":
    unittest.main()
