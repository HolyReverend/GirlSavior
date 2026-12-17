"""Run closed-editor UE Automation or inspect a recorded run. Python 3.10+."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

PROJECT = Path(__file__).resolve().parents[1]
UPROJECT = PROJECT / "GirlSavior.uproject"
DEFAULT_ENGINE = Path("C:/Program Files/Epic Games/UE_5.9/Engine")
DISCOVERY = re.compile(r"LogAutomationCommandLine: Display: Found (\d+) automation tests? based on '([^']+)'")
COMPLETION = re.compile(r"LogAutomationCommandLine: Display: \*+ TEST COMPLETE\. EXIT CODE: (-?\d+) \*+")
RESULT = re.compile(r"LogAutomationController: .*?Test Completed\. Result=\{(\w+)\} .*?Path=\{([^}]+)\}")
TOTALS = ("succeeded", "succeededWithWarnings", "failed", "notRun", "inProcess")


def load_json(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def warning_key(name, message):
    # A new random run identifier alone is not a new warning.
    return name + " | " + re.sub(r"\bRunId=[0-9A-Fa-f]{32}\b", "RunId=<id>", message)


def inspect_report(report, selection):
    counts = dict.fromkeys(TOTALS, 0)
    warnings = Counter()
    failures, issues, states = {}, [], {}
    for test in report["tests"]:
        name = test["fullTestPath"]
        if not name or not name.casefold().startswith(selection.casefold()) or name in states:
            issues.append(f"Unexpected or duplicate test: {name}")
        state = states[name] = test["state"]
        events = [entry["event"] for entry in test["entries"]]
        messages = [event["message"] for event in events if event["type"] == "Warning"]
        errors = [event["message"] for event in events if event["type"] == "Error"]
        if test["warnings"] != len(messages) or test["errors"] != len(errors):
            issues.append(f"Event counts disagree: {name}")
        warnings.update(warning_key(name, message) for message in messages)
        if state == "Fail" or errors or test["errors"]:
            counts["failed"] += 1
            failures[name] = errors or [f"state={state}, errors={test['errors']}"]
        elif state == "Success":
            counts["succeededWithWarnings" if messages else "succeeded"] += 1
        else:
            counts["inProcess" if state == "InProcess" else "notRun"] += 1
            issues.append(f"{name}: {state}")
    if not states:
        issues.append("Empty report")
    if any(report[key] != counts[key] for key in TOTALS):
        issues.append("Report totals disagree with test entries")
    if report.get("skipped", 0):
        issues.append("Skipped tests")
    return dict(counts=counts, warnings=dict(warnings), failures=failures, issues=issues, states=states)


def inspect_run(report_path, log_path, selection, exit_code, baseline=None):
    log = log_path.read_text(encoding="utf-8-sig", errors="replace")
    found = DISCOVERY.findall(log)
    if found == [("0", selection)] or (not found and re.search(
            r"LogAutomationCommandLine: Error: No automation tests (?:matched|(?:were |have been )?found (?:based on|matching)) '"
            + re.escape(selection) + "'", log, re.I)):
        return dict(status="NO_MATCHES", issues=["No tests matched " + selection])
    report = load_json(report_path)
    result = inspect_report(report, selection)
    issues = result["issues"]
    instances = set(re.findall(r"\| Instance: ([A-Fa-f0-9]{32})\b", log))
    devices = {device["instance"] for device in report["devices"]}
    if len(devices) != 1 or devices != instances:
        issues.append("Cannot match report to logged editor instance")
    if found != [(str(len(result["states"])), selection)]:
        issues.append("Discovery count or filter mismatch")
    completed = RESULT.findall(log)
    if len(completed) != len(result["states"]) or {n: s for s, n in completed} != result["states"]:
        issues.append("Log results disagree with report")
    terminal_codes = COMPLETION.findall(log)
    # Legacy -TestExit runs stop before the command-line ;Quit marker.
    queue_counts = re.findall(r"LogAutomationCommandLine: Display: \.\.\.Automation Test Queue Empty (\d+) tests? performed\.", log)
    queue_exit = (not terminal_codes and queue_counts == [str(len(result["states"]))]
                  and "LogExit: Display: **** TestExit: Automation Test Queue Empty ****" in log)
    if terminal_codes != ["0"] and not queue_exit:
        issues.append("Missing or unsuccessful Automation completion")
    if exit_code != 0:
        issues.append(f"Process exit {exit_code}")
    startup = log.split("LogAutomationCommandLine: Display: Found ", 1)[0]
    result["startupErrors"] = [line for line in startup.splitlines() if ": Error:" in line]
    # Keep the two known pre-discovery diagnostics visible even on passing runs.
    if len(result["startupErrors"]) > 2 or any(
            not line.endswith("LogAutomationTest: Error: Condition failed") for line in result["startupErrors"]):
        issues.append("Unexpected startup errors")
    if re.search(r"Fatal error:|Unhandled Exception:|Assertion failed:|Ensure condition failed:", log):
        issues.append("Crash, assertion or ensure in log")
    if baseline:
        previous = inspect_report(load_json(baseline), selection)
        if previous["issues"] or previous["failures"]:
            issues.append("Invalid or failed baseline")
        else:
            result["addedTests"] = sorted(result["states"].keys() - previous["states"].keys())
            result["missingTests"] = sorted(previous["states"].keys() - result["states"].keys())
            if result["missingTests"]:
                issues.append("Missing baseline tests")
            result["newWarnings"] = dict(Counter(result["warnings"]) - Counter(previous["warnings"]))
    result["status"] = "FAIL" if result["failures"] else "INCOMPLETE" if issues else "PASS"
    return result


def launch(args, directory, summary):
    editor = args.engine / "Binaries/Win64/UnrealEditor-Cmd.exe"
    build = args.engine / "Build/BatchFiles/Build.bat"
    if not editor.is_file() or load_json(UPROJECT)["EngineAssociation"] != "5.9":
        raise ValueError("Check engine path and project version")
    # Never displace a live editor or build over its loaded DLL.
    running = subprocess.check_output(
        ["powershell.exe", "-NoProfile", "-NonInteractive", "-Command",
         "Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction Ignore | Select-Object -ExpandProperty Id; exit 0"],
        timeout=20, text=True)
    if running.strip():
        raise ValueError("Editor running, use the live route or wait for it to close")
    if not args.skip_build:
        with (directory / "Build.log").open("wb") as stream:
            code = subprocess.run([str(build), "GirlSaviorEditor", "Win64", "Development",
                                   f"-Project={UPROJECT}", "-WaitMutex", "-NoHotReloadFromIDE"],
                                  stdout=stream, stderr=subprocess.STDOUT).returncode
        summary["buildExit"] = code
        lines = (directory / "Build.log").read_text(encoding="utf-8", errors="replace").splitlines()
        summary["buildWarnings"] = [line for line in lines if re.search(r"\bwarning(?: [A-Z]+\d+)?:", line, re.I)]
        if code:
            summary["status"] = "BUILD_FAILED"
            first = next((line for line in lines if re.search(r"\berror(?: [A-Z]+\d+)?:", line, re.I)), "see Build.log")
            raise ValueError(f"Build exit {code}: {first}")
    command = [str(editor), str(UPROJECT), "-unattended", "-nop4", "-nosplash",
               f"-ExecCmds=Automation RunTests {args.filter};Quit",
               f"-ReportExportPath={directory}", f"-abslog={directory / 'Tests.log'}"]
    if not args.render:
        command.append("-NullRHI")
    summary["command"] = command
    with (directory / "Console.log").open("wb") as stream:
        return subprocess.run(command, timeout=args.timeout, stdout=stream, stderr=subprocess.STDOUT).returncode


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--filter", default="GirlSavior.", help="Single GirlSavior test name or prefix")
    parser.add_argument("--baseline", type=Path, help="Known good index.json for the same selection")
    parser.add_argument("--engine", type=Path, default=DEFAULT_ENGINE, help="UE 5.9 Engine directory")
    parser.add_argument("--skip-build", action="store_true", help="Only for verified current binaries")
    parser.add_argument("--render", action="store_true", help="Omit NullRHI for graphics-dependent tests")
    parser.add_argument("--timeout", type=int, default=900, help="Automation timeout in seconds")
    parser.add_argument("--inspect", type=Path, help="Existing index.json, no launch")
    parser.add_argument("--log", type=Path)
    parser.add_argument("--exit-code", type=int, help="Recorded process exit for --inspect")
    args = parser.parse_args()
    if not re.fullmatch(r"GirlSavior\.[A-Za-z0-9_.]*", args.filter) or args.timeout < 1:
        parser.error("Use a single GirlSavior. prefix and a positive timeout")
    if (args.inspect is None) != (args.log is None) or (args.inspect is None) != (args.exit_code is None):
        parser.error("--inspect, --log and --exit-code belong together")
    root = PROJECT / "Saved/AutomationRuns"
    root.mkdir(exist_ok=True, parents=True)
    directory = Path(tempfile.mkdtemp(dir=root, prefix="inspect-" if args.inspect else "run-"))
    report, log = args.inspect or directory / "index.json", args.log or directory / "Tests.log"
    summary = dict(status="INCOMPLETE", filter=args.filter, report=str(report.resolve()),
                   log=str(log.resolve()), baseline=str(args.baseline.resolve()) if args.baseline else None,
                   mode="recorded" if args.inspect else "live", buildExit=None)
    try:
        code = args.exit_code if args.inspect else launch(args, directory, summary)
        summary["exitCode"] = code
        summary.update(inspect_run(report, log, args.filter, code, args.baseline))
    except (OSError, ValueError, KeyError, TypeError, AttributeError, subprocess.SubprocessError) as error:
        summary["issues"] = [str(error)]
    output = directory / "Summary.json"
    output.write_text(json.dumps(summary, indent=2, ensure_ascii=False), encoding="utf-8")
    print(summary["mode"], args.filter, summary["status"], "build exit:", summary["buildExit"],
          "build warnings:", len(summary["buildWarnings"]) if "buildWarnings" in summary else "not run")
    if "counts" in summary:
        print(summary["counts"], "startup errors:", len(summary["startupErrors"]),
              "new warnings by test:", sum(summary["newWarnings"].values()) if "newWarnings" in summary else "unknown")
        if summary.get("newWarnings"):
            print(next(iter(summary["newWarnings"]))[:400])
    if summary.get("failures"):
        name, messages = next(iter(summary["failures"].items()))
        print(name, messages[0][:400])
    for issue in summary["issues"][:3]:
        print(issue[:400])
    print(output)
    return 0 if summary["status"] == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main())
