"""Plays automatio.ai: answers by the words in the question and writes every request down."""
import http.server
import json

LOG = open("sent.jsonl", "a", buffering=1)
jobs = {}


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def reply(self, code, body, chunked=True):
        data = json.dumps(body, ensure_ascii=False).encode() if not isinstance(body, bytes) else body
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("CF-Ray", f"{len(jobs)}-TEST")
        self.send_header("Transfer-Encoding" if chunked else "Content-Length", "chunked" if chunked else str(len(data)))
        self.end_headers()
        if chunked:
            for at in range(0, len(data), 7):
                part = data[at : at + 7]
                self.wfile.write(b"%x\r\n" % len(part) + part + b"\r\n")
            self.wfile.write(b"0\r\n\r\n")
        else:
            self.wfile.write(data)
        self.close_connection = True

    def good(self):
        return self.headers.get("Authorization") == "Bearer test-key"

    def do_GET(self):
        if not self.good():
            return self.reply(401, {"error": "no"})
        if self.path == "/api/v1/me":
            return self.reply(200, {"key": {"id": 1}})
        job = jobs[self.path.split("/")[-1]]
        job["polls"] += 1
        goal = job["goal"]
        if "LOST" in goal:
            return self.reply(502, b"<html>bad gateway</html>", chunked=False)
        if job["polls"] < 2:
            return self.reply(200, {"jobId": "x", "status": "running"})
        if "ENDS" in goal:
            return self.reply(200, {"jobId": "x", "status": "failed", "creditsSpent": 3})
        text = 'Caf\u00e9 "Zur Br\u00fccke"\nopens at 9, costs 4 \u20ac.' if "LONG" not in goal else "0123456789" * 600
        if "REMARK" in goal:
            text = "I have the facts. Here is the answer:\n\n=== TEXT ===\n\nOpen until 9."
        return self.reply(200, {"extra": [1, {"result": "no"}], "status": "completed", "result": text, "creditsSpent": 57}, chunked="LENGTH" not in goal)

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        LOG.write(json.dumps({"key": self.headers.get("Authorization"), **body}) + "\n")
        if "EMPTY" in body["goal"]:
            return self.reply(402, {"error": "credits"})
        name = f"job-{len(jobs)}"
        jobs[name] = {"goal": body["goal"], "polls": 0}
        self.reply(202, {"jobId": name, "status": "running"})

    def log_message(self, *args):
        pass


http.server.ThreadingHTTPServer(("0.0.0.0", 9000), Handler).serve_forever()
