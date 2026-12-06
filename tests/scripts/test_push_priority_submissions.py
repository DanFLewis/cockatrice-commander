"""Tests for scripts/push_priority_submissions.sh against a local bare repository (no network)."""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

SCRIPT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "scripts", "push_priority_submissions.sh"))
BRANCH = "priority-deck-submissions"


def find_bash():
    cands = [os.environ.get("PRIORITY_TEST_BASH")]
    if sys.platform == "win32":
        cands += [r"C:\Program Files\Git\bin\bash.exe", r"C:\Program Files (x86)\Git\bin\bash.exe"]
    else:
        cands.append(shutil.which("bash"))
    return next((c for c in cands if c and os.path.exists(c)), None)


BASH = find_bash()
GIT_ENV = dict(os.environ, GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@example.com",
               GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@example.com", GIT_TERMINAL_PROMPT="0")


def git(cwd, *args):
    return subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True, text=True, env=GIT_ENV).stdout


DECK = "# name: %s\n# commander: Brago\n# submitted_by: alice\n1 Brago\n1 Sol Ring\n"


@unittest.skipUnless(BASH, "no bash available")
class PushScriptTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.tmp, True)
        self.bare = os.path.join(self.tmp, "remote.git")
        seed = os.path.join(self.tmp, "seed")
        git(self.tmp, "init", "-q", "--bare", self.bare)
        git(self.tmp, "init", "-q", seed)
        os.makedirs(os.path.join(seed, "docs", "priority-decks"))
        with open(os.path.join(seed, "docs", "priority-decks", "existing.txt"), "w") as f:
            f.write(DECK % "Existing")
        git(seed, "add", "-A")
        git(seed, "commit", "-q", "-m", "seed")
        git(seed, "branch", "-M", "commander-rules")
        git(seed, "push", "-q", self.bare, "commander-rules")
        self.clone = os.path.join(self.tmp, "clone")
        git(self.tmp, "clone", "-q", self.bare, self.clone)
        git(self.clone, "remote", "rename", "origin", "commander")
        self.subs = os.path.join(self.tmp, "subs")
        os.makedirs(self.subs)

    def put(self, name, text=None):
        with open(os.path.join(self.subs, name), "w", newline="\n") as f:
            f.write(text or DECK % name)

    def run_script(self, *extra):
        return subprocess.run([BASH, SCRIPT, self.clone, self.subs, *extra], capture_output=True, text=True, env=GIT_ENV)

    def remote_files(self, ref):
        out = git(self.bare, "ls-tree", "-r", "--name-only", ref, "--", "docs/priority-decks")
        return sorted(os.path.basename(x) for x in out.split())

    def test_pushes_new_files_and_clears_them(self):
        self.put("a.txt")
        self.put("b.txt")
        self.put("c.txt.tmp")  # partial server write, must be ignored
        r = self.run_script()
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(self.remote_files(BRANCH), ["a.txt", "b.txt", "existing.txt"])
        self.assertEqual(sorted(os.listdir(self.subs)), ["c.txt.tmp"])
        self.assertIn("Add 2 priority deck", git(self.bare, "log", "-1", "--format=%s", BRANCH))
        # commander-rules was never touched
        self.assertEqual(self.remote_files("commander-rules"), ["existing.txt"])
        self.assertEqual(git(self.bare, "branch", "--list").split().count("commander-rules"), 1)

    def test_idempotent_and_empty_runs_do_nothing(self):
        r = self.run_script()
        self.assertEqual(r.returncode, 0)
        self.assertEqual(git(self.bare, "branch", "--list", BRANCH).strip(), "")
        self.put("a.txt")
        self.run_script()
        head = git(self.bare, "rev-parse", BRANCH)
        self.run_script()
        self.assertEqual(git(self.bare, "rev-parse", BRANCH), head)
        # the same file reappearing (e.g. a failed delete) is dropped without a new commit
        self.put("a.txt", DECK % "a.txt")
        r = self.run_script()
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertEqual(git(self.bare, "rev-parse", BRANCH), head)
        self.assertEqual(os.listdir(self.subs), [])

    def test_same_name_different_content_keeps_both(self):
        self.put("a.txt")
        self.run_script()
        self.put("a.txt", DECK % "other")
        self.assertEqual(self.run_script().returncode, 0)
        self.assertEqual(self.remote_files(BRANCH), ["a-2.txt", "a.txt", "existing.txt"])

    def test_rejected_push_fetches_merges_and_retries(self):
        self.put("a.txt")
        self.assertEqual(self.run_script().returncode, 0)
        # another host pushes to the branch behind our back
        other = os.path.join(self.tmp, "other")
        git(self.tmp, "clone", "-q", "-b", BRANCH, self.bare, other)
        with open(os.path.join(other, "docs", "priority-decks", "z.txt"), "w") as f:
            f.write(DECK % "z")
        git(other, "add", "-A")
        git(other, "commit", "-q", "-m", "other host")
        git(other, "push", "-q", "origin", BRANCH)
        # make our clone believe it is up to date: a hook-free way is to stop fetch refreshing; instead pre-push
        # rejection is simulated by a local commit on a stale branch
        git(self.clone, "fetch", "-q", "commander")
        git(self.clone, "checkout", "-q", "-B", BRANCH, "commander/" + BRANCH + "~1")
        git(self.clone, "update-ref", "refs/remotes/commander/" + BRANCH, "commander/" + BRANCH + "~1")
        hook = os.path.join(self.bare, "hooks", "pre-receive")  # reject the first push only
        marker = os.path.join(self.tmp, "rejected-once")
        with open(hook, "w", newline="\n") as f:
            f.write('#!/bin/sh\nif [ ! -e "%s" ]; then touch "%s"; echo no >&2; exit 1; fi\n' % (
                marker.replace("\\", "/"), marker.replace("\\", "/")))
        os.chmod(hook, 0o755)
        self.put("b.txt")
        r = self.run_script()
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn("retrying once", r.stderr)
        self.assertEqual(self.remote_files(BRANCH), ["a.txt", "b.txt", "existing.txt", "z.txt"])
        self.assertEqual(os.listdir(self.subs), [])

    def test_failed_push_keeps_files(self):
        self.put("a.txt")
        git(self.tmp, "config", "-f", os.path.join(self.bare, "config"), "receive.denyDeletes", "true")
        hook = os.path.join(self.bare, "hooks", "pre-receive")
        with open(hook, "w", newline="\n") as f:
            f.write("#!/bin/sh\nexit 1\n")
        os.chmod(hook, 0o755)
        r = self.run_script()
        self.assertNotEqual(r.returncode, 0)
        self.assertEqual(os.listdir(self.subs), ["a.txt"])

    def test_missing_dir_and_bad_clone(self):
        shutil.rmtree(self.subs)
        self.assertEqual(self.run_script().returncode, 0)
        os.makedirs(self.subs)
        self.put("a.txt")
        r = subprocess.run([BASH, SCRIPT, self.tmp, self.subs], capture_output=True, text=True, env=GIT_ENV)
        self.assertEqual(r.returncode, 2)


if __name__ == "__main__":
    unittest.main()
