"""Run with python -B GirlSavior/Tests/TestRunAutomation.py."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from RunAutomation import inspect_run


class AutomationEvidenceTests(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.name = "GirlSavior.Example"
        self.instance = "A" * 32
        self.row = dict(fullTestPath=self.name, state="Success", errors=0, warnings=0, entries=[])
        self.report = dict(devices=[dict(instance=self.instance)], tests=[self.row],
                           succeeded=1, succeededWithWarnings=0, failed=0, notRun=0, inProcess=0)
        self.log = (f"| Instance: {self.instance}\n"
                    "LogAutomationCommandLine: Display: Found 1 automation tests based on 'GirlSavior.'\n"
                    f"LogAutomationController: Display: Test Completed. Result={{Success}} Name={{Example}} Path={{{self.name}}}\n"
                    "LogAutomationCommandLine: Display: **** TEST COMPLETE. EXIT CODE: 0 ****\n")

    def check_run(self, code=0, baseline=None):
        report_path, log_path = self.root / "index.json", self.root / "Tests.log"
        report_path.write_text(json.dumps(self.report), encoding="utf-8")
        log_path.write_text(self.log, encoding="utf-8")
        return inspect_run(report_path, log_path, "GirlSavior.", code, baseline)

    def test_requires_process_success(self):
        self.assertEqual(self.check_run()["status"], "PASS")
        self.assertEqual(self.check_run(7)["status"], "INCOMPLETE")

    def test_rejects_mixed_sessions(self):
        self.log = self.log.replace(self.instance, "B" * 32)
        self.assertEqual(self.check_run()["status"], "INCOMPLETE")

    def test_assertion_in_success_entry(self):
        self.row.update(errors=1, entries=[dict(event=dict(type="Error", message="broken"))])
        result = self.check_run()
        self.assertEqual(result["status"], "FAIL")
        self.assertEqual(result["failures"][self.name], ["broken"])

    def test_no_matches(self):
        self.log = self.log.replace("Found 1", "Found 0")
        self.assertEqual(self.check_run()["status"], "NO_MATCHES")
        self.log = "LogAutomationCommandLine: Error: No automation tests matched 'GirlSavior.'"
        self.assertEqual(self.check_run(255)["status"], "NO_MATCHES")

    def test_legacy_exit_requires_exact_queue_count(self):
        self.log = self.log.split("**** TEST COMPLETE")[0] + (
            "...Automation Test Queue Empty 1 tests performed.\n"
            "LogExit: Display: **** TestExit: Automation Test Queue Empty ****")
        self.assertEqual(self.check_run()["status"], "PASS")
        self.log = self.log.replace("Empty 1", "Empty 2")
        self.assertEqual(self.check_run()["status"], "INCOMPLETE")

    def test_discovery_or_completion_mismatch(self):
        log = self.log
        for before, after in [("Found 1", "Found 2"), ("'GirlSavior.'", "'Other.'"),
                              ("EXIT CODE: 0", "EXIT CODE: 1"), ("TEST COMPLETE", "STOPPED"),
                              ("Result={Success}", "Result={Fail}")]:
            with self.subTest(before=before):
                self.log = log.replace(before, after)
                self.assertEqual(self.check_run()["status"], "INCOMPLETE")

    def test_unfinished_skipped_and_unexpected(self):
        for state in ("InProcess", "NotRun", "Skipped", "Unknown"):
            self.row["state"] = state
            self.assertEqual(self.check_run()["status"], "INCOMPLETE")
        self.row.update(state="Success", fullTestPath="Other.Example")
        self.assertEqual(self.check_run()["status"], "INCOMPLETE")

    def test_duplicate_and_totals(self):
        self.report["succeeded"] = 2
        self.assertEqual(self.check_run()["status"], "INCOMPLETE")
        self.report["tests"].append(self.row)
        self.assertEqual(self.check_run()["status"], "INCOMPLETE")

    def test_missing_baseline_test(self):
        baseline = self.root / "previous.json"
        previous = dict(self.report, tests=[self.row, dict(self.row, fullTestPath="GirlSavior.Missing")], succeeded=2)
        baseline.write_text(json.dumps(previous))
        result = self.check_run(baseline=baseline)
        self.assertEqual(result["status"], "INCOMPLETE")
        self.assertEqual(result["missingTests"], ["GirlSavior.Missing"])

    def test_warning_diff_keeps_multiplicity(self):
        baseline = self.root / "previous.json"
        self.report.update(succeeded=0, succeededWithWarnings=1)
        self.row.update(warnings=1, entries=[dict(event=dict(type="Warning", message="RunId=" + "A" * 32))])
        baseline.write_text(json.dumps(self.report))
        self.row["entries"][0]["event"]["message"] = "RunId=" + "B" * 32
        self.assertEqual(self.check_run(baseline=baseline)["newWarnings"], {})
        self.row["entries"] *= 2
        self.row["warnings"] = 2
        result = self.check_run(baseline=baseline)
        self.assertEqual(result["status"], "PASS")
        self.assertEqual(sum(result["newWarnings"].values()), 1)

    def test_unexpected_startup_error_or_crash(self):
        original = self.log
        for error in ("LogInit: Error: missing", "Fatal error: broken", "Ensure condition failed: bad"):
            self.log = error + "\n" + original
            self.assertEqual(self.check_run()["status"], "INCOMPLETE")


if __name__ == "__main__":
    unittest.main()
