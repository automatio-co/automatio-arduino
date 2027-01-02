"""Reads the emulator's output and what the stand-in got."""
import json
import sys

text = open("serial.txt", errors="replace").read()
rows = [json.loads(line) for line in open("sent.jsonl")]
first = rows[0]
print(first["goal"])
checks = {
    "the emulator passed": "DONE: all passed" in text,
    "the question came whole": first["goal"].startswith('Where can I get "coffee" in K\u00f6ln?\n\\ now\n\nAnswer in the language'),
    "the length is asked for": "at most 300 characters" in first["goal"],
    "a line before the answer is asked for": "=== TEXT ===" in first["goal"],
    "every question has a number of its own": len({row["idempotencyKey"] for row in rows}) == len(rows) >= 9,
    "a wrong key sends no question": all(row["key"] == "Bearer test-key" for row in rows),
    "the questions are those asked": [row["goal"].split("\n")[0].split()[0] for row in rows[1:9]] == ["LENGTH", "LONG", "REMARK", "ENDS", "EMPTY", "LOST", "SLOW", "POLL"],
}
for name, good in checks.items():
    print("ok   " if good else "FAIL ", name)
sys.exit(not all(checks.values()))
