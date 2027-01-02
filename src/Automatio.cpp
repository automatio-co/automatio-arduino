// Automatio for Arduino, MIT licence
#include "Automatio.h"

#include <ArduinoJson.h>

static const unsigned long READ_TIMEOUT = 20000UL;
static const unsigned long POLL_EVERY = 8000UL;
// An agent can begin with a remark about its work. Only what stands below this line is the answer.
static const char MARKER[] = "=== TEXT ===";

struct Automatio::Reply {
  int status = 0;
  String job, state, result;
  long credits = 0;
};

namespace {

// The body of an HTTP/1.1 answer, with or without chunks, as ArduinoJson reads it.
class Body {
public:
  Body(Client &client) : _client(client) {}

  bool chunked = false;
  long length = -1;  // -1: until the server closes

  // One line without its end. False when nothing came in time.
  bool line(String &out, unsigned int most = 200) {
    out = "";
    for (;;) {
      int c = raw();
      if (c < 0) return false;
      if (c == '\n') return true;
      if (c != '\r' && out.length() < most) out += (char)c;
    }
  }

  int read() {
    if (_end) return -1;
    if (chunked && _chunk == 0) {
      String size;
      if (_started && !line(size)) return stop();  // the end of the chunk before
      _started = true;
      if (!line(size)) return stop();
      _chunk = strtol(size.c_str(), nullptr, 16);
      if (_chunk <= 0) return stop();
    }
    if (!chunked && length == 0) return stop();
    int c = raw();
    if (c < 0) return stop();
    if (chunked) _chunk--;
    else if (length > 0) length--;
    return c;
  }

  size_t readBytes(char *buffer, size_t size) {
    size_t n = 0;
    for (int c; n < size && (c = read()) >= 0;) buffer[n++] = (char)c;
    return n;
  }

private:
  int raw() {
    unsigned long since = millis();
    while (!_client.available()) {
      if (!_client.connected() || millis() - since > READ_TIMEOUT) return -1;
      delay(5);
    }
    return _client.read();
  }

  int stop() {
    _end = true;
    return -1;
  }

  Client &_client;
  long _chunk = 0;
  bool _started = false, _end = false;
};

bool header(const String &line, const char *name, String &value) {
  size_t n = strlen(name);
  if (line.length() <= n || line[n] != ':') return false;
  for (size_t i = 0; i < n; i++)
    if (tolower(line[i]) != name[i]) return false;
  value = line.substring(n + 1);
  value.trim();
  return true;
}

}  // namespace

Automatio::Automatio(Client &client, const char *apiKey) : _client(client), _key(apiKey) {}

bool Automatio::request(const char *method, const String &path, const String &body, Reply &reply) {
  _client.stop();
  if (!_client.connect(_host, _port)) return false;

  String head = String(method) + " /api/v1" + path + " HTTP/1.1\r\nHost: " + _host + "\r\nAuthorization: Bearer " + _key
              + "\r\nUser-Agent: automatio-arduino/1.0.1\r\nAccept: application/json\r\nConnection: close\r\n";
  if (body.length()) head += "Content-Type: application/json\r\nContent-Length: " + String(body.length()) + "\r\n";
  head += "\r\n";
  _client.write((const uint8_t *)head.c_str(), head.length());
  if (body.length()) _client.write((const uint8_t *)body.c_str(), body.length());
  _client.flush();

  Body in(_client);
  String line, value, seed;
  if (!in.line(line) || !line.startsWith("HTTP/1.")) {
    _client.stop();
    return false;
  }
  reply.status = line.substring(9, 12).toInt();
  while (in.line(line) && line.length()) {
    if (header(line, "transfer-encoding", value)) in.chunked = value.indexOf("chunked") >= 0;
    else if (header(line, "content-length", value)) in.length = value.toInt();
    else if (header(line, "date", value) || header(line, "cf-ray", value)) seed += value;
  }
  // Date and request number of the server make a question of this board unique, also right after a reset.
  if (seed.length()) _seed = seed;

  JsonDocument only, doc;
  only["jobId"] = only["status"] = only["result"] = only["creditsSpent"] = true;
  DeserializationError bad = deserializeJson(doc, in, DeserializationOption::Filter(only));
  _client.stop();
  if (bad) return reply.status >= 400;  // the number says enough
  reply.job = doc["jobId"] | "";
  reply.state = doc["status"] | "";
  reply.result = doc["result"] | "";
  reply.credits = doc["creditsSpent"] | 0L;
  return true;
}

String Automatio::why(int status) const {
  if (status == 401 || status == 403) return F("the API key was refused");
  if (status == 402) return F("the Automatio account has no credits left");
  if (status == 429) return F("too many requests, try again later");
  return String(F("automatio.ai answered with ")) + status;
}

bool Automatio::fail(const String &why) {
  _state = FAILED;
  _error = why;
  return false;
}

bool Automatio::start(const String &question) {
  if (_state == RUNNING) {
    _error = F("a question is running already");
    return false;
  }
  _answer = _error = _job = "";
  _credits = 0;
  _misses = 0;
  if (!question.length()) return fail(F("the question is empty"));
  if (_questions >= _maxQuestions) return fail(F("no more questions until the next start, see setMaxQuestions()"));

  if (!_seed.length()) {
    Reply me;
    if (!request("GET", "/me", "", me)) return fail(F("no connection to automatio.ai"));
    if (me.status != 200) return fail(why(me.status));
  }

  JsonDocument doc;
  String goal = question;
  if (_length) {
    goal += "\n\nAnswer in the language of the question, in plain text of at most ";
    goal += _length;
    goal += " characters, for a small display. No Markdown, no list of sources. "
            "Write a line that holds only === TEXT === directly before the answer: what stands above it is not shown.";
  }
  doc["goal"] = goal;
  String id = "arduino-";
  uint32_t hash = 2166136261UL;
  for (unsigned int i = 0; i < _seed.length(); i++) {
    hash = (hash ^ (uint8_t)_seed[i]) * 16777619UL;
  }
  id += String(hash, HEX);
  id += '-';
  id += String((unsigned long)micros(), HEX);
  id += '-';
  id += _questions;
  doc["idempotencyKey"] = id;
  String body;
  serializeJson(doc, body);
  if (doc.overflowed() || body.length() < measureJson(doc)) return fail(F("not enough memory for the question"));

  _questions++;
  Reply reply;
  if (!request("POST", "/agent", body, reply)) return fail(F("no connection to automatio.ai"));
  if (reply.status >= 300 || !reply.job.length()) return fail(why(reply.status));
  _job = reply.job;
  _asked = millis();
  _state = RUNNING;
  return true;
}

Automatio::State Automatio::poll() {
  if (_state != RUNNING || millis() - _asked < POLL_EVERY) return _state;
  Reply reply;
  bool came = request("GET", "/agent/" + _job, "", reply);
  _asked = millis();
  if (!came || reply.status >= 500 || reply.status == 429) {
    if (++_misses >= 5) fail(came ? why(reply.status) : String(F("the connection to automatio.ai was lost")));
    return _state;
  }
  _misses = 0;
  _credits = reply.credits;
  if (reply.status != 200) {
    fail(why(reply.status));
  } else if (reply.state == "completed" && reply.result.length()) {
    _answer = reply.result;
    int line = _answer.indexOf(MARKER);
    if (line >= 0) {
      String text = _answer.substring(line + strlen(MARKER));
      text.trim();
      if (text.length()) _answer = text;
    }
    _error = "";
    _state = DONE;
  } else if (reply.state != "running") {
    fail(String(F("no answer, the run ended as ")) + reply.state);
  }
  return _state;
}

bool Automatio::ask(const String &question, String &answer, unsigned long timeoutMs) {
  unsigned long since = millis();
  if (!start(question)) return false;
  while (poll() == RUNNING) {
    if (millis() - since > timeoutMs) return fail(F("no answer in time"));
    delay(50);
  }
  if (_state != DONE) return false;
  answer = _answer;
  return true;
}
