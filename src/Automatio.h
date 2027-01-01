// Automatio for Arduino, MIT licence
// Asks a question and gets a short answer from the web. A large language model at automatio.ai writes it.
#pragma once

#include <Arduino.h>
#include <Client.h>

class Automatio {
public:
  enum State { IDLE, RUNNING, DONE, FAILED };

  // client must speak TLS and check the certificate of automatio.ai.
  Automatio(Client &client, const char *apiKey);

  // Asks and waits for the answer, usually about a minute. False: error() says why.
  bool ask(const String &question, String &answer, unsigned long timeoutMs = 240000UL);

  // The same without waiting: start() once, then poll() in loop() until it is DONE or FAILED.
  bool start(const String &question);
  State poll();

  State state() const { return _state; }
  const String &answer() const { return _answer; }
  const String &error() const { return _error; }
  long credits() const { return _credits; }  // what the last answer cost

  // The longest answer to ask for, in characters. 0 sends the question without this request.
  void setLength(unsigned int characters) { _length = characters; }

  // Questions allowed since the board started, so that a mistake in loop() does not use up the account.
  void setMaxQuestions(unsigned int questions) { _maxQuestions = questions; }

  void setServer(const char *host, uint16_t port) {
    _host = host;
    _port = port;
  }

private:
  struct Reply;
  bool request(const char *method, const String &path, const String &body, Reply &reply);
  bool fail(const String &why);
  String why(int status) const;

  Client &_client;
  const char *_key;
  const char *_host = "automatio.ai";
  uint16_t _port = 443;
  State _state = IDLE;
  String _job, _answer, _error, _seed;
  long _credits = 0;
  unsigned long _asked = 0;
  unsigned int _length = 300, _maxQuestions = 20, _questions = 0, _misses = 0;
};
