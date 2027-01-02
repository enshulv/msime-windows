"""Run dev-build-version.py inside throwaway repositories with real git tags."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / "dev-build-version.py"


class DevBuildVersionTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.repo = self.root / "repo"
        self.environment = {
            key: value
            for key, value in os.environ.items()
            if key != "GITHUB_ACTIONS" and not key.startswith("GIT_")
        }
        self.environment.update(
            GIT_CONFIG_GLOBAL=os.devnull,
            GIT_CONFIG_NOSYSTEM="1",
            GIT_AUTHOR_NAME="t",
            GIT_AUTHOR_EMAIL="t@example.invalid",
            GIT_COMMITTER_NAME="t",
            GIT_COMMITTER_EMAIL="t@example.invalid",
        )
        (self.repo / "scripts").mkdir(parents=True)
        shutil.copy(SCRIPT, self.repo / "scripts")
        (self.repo / "version.txt").write_text("0.7.1\n", encoding="utf-8")
        self.git("init", "--quiet", "--initial-branch=develop")
        self.git("add", ".")
        self.commit("first")

    def git(self, *args):
        subprocess.run(["git", "-C", self.repo, *args], env=self.environment, check=True, capture_output=True)

    def commit(self, message):
        self.git("commit", "--quiet", "--allow-empty", "-m", message)

    def release(self, *tags):
        for tag in tags:
            self.git("tag", tag)
        self.commit(f"after {tags[-1]}")

    def run_script(self, *args, ci=False, repo=None):
        environment = dict(self.environment)
        if ci:
            environment["GITHUB_ACTIONS"] = "true"
        return subprocess.run(
            [sys.executable, (repo or self.repo) / "scripts" / SCRIPT.name, *args],
            env=environment,
            capture_output=True,
            encoding="utf-8",
        )

    def base(self, **options):
        result = self.run_script("--base", **options)
        self.assertEqual(result.returncode, 0, result.stderr)
        return result.stdout.strip()

    def assert_ci_refuses(self, repo=None):
        result = self.run_script("--base", ci=True, repo=repo)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertEqual(result.stdout, "")
        self.assertIn("release tag", result.stderr)
        self.assertIn("fetch-depth: 0", result.stderr)

    def test_highest_release_tag_in_history_wins_over_version_file(self):
        self.release("v0.9.9")
        self.release("v0.16.2")
        for ci in (False, True):
            result = self.run_script("--base", ci=ci)
            self.assertEqual((result.stdout, result.stderr), ("0.16.2\n", ""))

    def test_versions_compare_as_numbers_not_by_age_or_text(self):
        self.release("v0.16.2")
        self.release("v0.9.9")
        self.assertEqual(self.base(), "0.16.2")

    def test_annotated_tag_on_head_counts(self):
        self.git("tag", "-a", "v0.16.2", "-m", "release")
        self.assertEqual(self.base(ci=True), "0.16.2")

    def test_only_plain_release_tags_count(self):
        self.release("v0.16.2")
        self.release("v9.0.0-beta", "v9.0.0-rc.1", "v9.0.0.1", "v9.0", "9.0.0", "nightly", "dict-9.0.0")
        self.assertEqual(self.base(), "0.16.2")

    def test_release_outside_current_history_is_ignored(self):
        self.release("v0.16.2")
        self.git("checkout", "--quiet", "-b", "side")
        self.commit("side work")
        self.git("tag", "v9.0.0")
        self.git("checkout", "--quiet", "develop")
        self.assertEqual(self.base(), "0.16.2")

    def test_version_file_higher_than_every_tag_wins(self):
        self.release("v0.6.0")
        self.assertEqual(self.base(ci=True), "0.7.1")

    def test_local_build_without_tags_falls_back_and_says_so(self):
        result = self.run_script("--base")
        self.assertEqual((result.returncode, result.stdout), (0, "0.7.1\n"))
        self.assertEqual(len(result.stderr.splitlines()), 1, result.stderr)
        self.assertIn("version.txt", result.stderr)

    def test_source_tree_without_git_still_builds_locally(self):
        plain = self.root / "plain"
        shutil.copytree(self.repo, plain, ignore=shutil.ignore_patterns(".git"))
        self.environment["GIT_CEILING_DIRECTORIES"] = str(self.root)
        result = self.run_script("--display", "--commit", "abcdef1", repo=plain)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertRegex(result.stdout, r"^0\.7\.1-dev\.\d{8}\.abcdef1\n$")

    def test_ci_without_any_release_tag_fails(self):
        self.assert_ci_refuses()

    def test_ci_with_only_unreachable_and_suffixed_tags_fails(self):
        self.git("tag", "v0.16.2-beta")
        self.git("checkout", "--quiet", "-b", "side")
        self.commit("side work")
        self.git("tag", "v0.16.2")
        self.git("checkout", "--quiet", "develop")
        self.assert_ci_refuses()

    def test_ci_shallow_checkout_fails_even_with_a_tag_on_head(self):
        self.release("v0.16.2")
        self.git("tag", "v0.8.0")
        shallow = self.root / "shallow"
        self.git("clone", "--quiet", "--depth=1", self.repo.as_uri(), str(shallow))
        self.git("-C", str(shallow), "fetch", "--quiet", "--depth=1", "origin", "tag", "v0.8.0")
        self.assert_ci_refuses(repo=shallow)

    def test_github_output_carries_one_consistent_version(self):
        self.release("v0.16.2")
        output = self.root / "output"
        output.write_text("earlier=1\n", encoding="utf-8")
        result = self.run_script("--github-output", str(output), "--channel", "nightly", ci=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        lines = output.read_text(encoding="utf-8").splitlines()
        values = dict(line.split("=", 1) for line in lines)
        self.assertEqual(set(values), {"earlier", "base", "date", "quad", "display"})
        self.assertEqual(values["base"], "0.16.2")
        self.assertEqual(values["quad"], f"0.16.2.{values['date']}")
        self.assertRegex(values["display"], rf"^0\.16\.2-nightly\.20{values['date']}\.[0-9a-f]{{12}}$")


if __name__ == "__main__":
    unittest.main()
