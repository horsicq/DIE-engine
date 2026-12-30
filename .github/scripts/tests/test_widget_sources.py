"""Check the Qt GUI widget manifests against what a clean checkout contains."""

from pathlib import Path
import re
import subprocess
import unittest


WIDGET = Path(__file__).resolve().parents[4] / "_mylibs" / "die_widget"


def local_sources(text, prefix):
    """Only direct inputs of this widget, excluding the ../ library includes."""
    pattern = re.compile(re.escape(prefix) + r'/([^/\s"()]+\.(?:cpp|h|ui))(?=[\s")]|$)')
    return {name for line in text.splitlines() for name in pattern.findall(line.split("#", 1)[0])}


def missing_sources(directory, sources, tracked):
    # A local build can succeed with files that never made it into Git.
    return {name for name in sources if name not in tracked or not (directory / name).is_file()}


class WidgetSources(unittest.TestCase):
    def setUp(self):
        manifest = (WIDGET / "die_widget.cmake").read_text(encoding="utf-8")
        self.cmake = local_sources(manifest, "${CMAKE_CURRENT_LIST_DIR}")

    def test_widget_sources_ship_with_gui(self):
        qmake = local_sources((WIDGET / "die_widget.pri").read_text(encoding="utf-8"), "$$PWD")
        self.assertTrue(self.cmake)
        self.assertSetEqual(self.cmake, qmake)
        names = subprocess.check_output(["git", "ls-files", "-z", "--", "."], cwd=WIDGET)
        tracked = set(names.decode("utf-8").split("\0"))
        self.assertSetEqual(missing_sources(WIDGET, self.cmake, tracked), set())

    def test_local_files_do_not_mask_an_incomplete_checkout(self):
        # Reproduce the original missing pair while both files exist locally.
        pair = {"dialogdiescriptdebugger.cpp", "dialogdiescriptdebugger.h"}
        self.assertTrue(all((WIDGET / name).is_file() for name in pair))
        self.assertSetEqual(missing_sources(WIDGET, self.cmake, self.cmake - pair), pair)


if __name__ == "__main__":
    unittest.main()
