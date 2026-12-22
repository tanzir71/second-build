// Checks the rules of Call Bell on a computer: two or three pretend boards and a radio that loses messages.
//   g++ -std=c++17 test_bell.cpp -o test_bell && ./test_bell
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <vector>

#include "../firmware/call_bell/bell_logic.h"

using namespace bell;

static int checks = 0, failed = 0;
#define CHECK(what) do { checks++; if (!(what)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #what); } } while (0)

// The air between the boards. "lose" decides which messages never arrive.
struct Air {
  std::vector<Bell *> boards;
  std::function<bool(const Packet &, int)> lose = [](const Packet &, int) { return false; };
  int sent[4] = {0, 0, 0, 0};   // how many of each type went out
  uint32_t ms = 0;

  // one step of 5 ms, like one turn of loop() on the real board
  void step() {
    ms += 5;
    for (size_t i = 0; i < boards.size(); i++) {
      boards[i]->tick(ms);
      Packet p;
      while (boards[i]->takePacket(p)) {
        const int n = sent[p.type]++;
        if (lose(p, n)) continue;
        for (size_t k = 0; k < boards.size(); k++)
          if (k != i) boards[k]->receive((const uint8_t *)&p, sizeof p, ms);
      }
    }
  }
  void run(uint32_t forMs) { for (uint32_t t = 0; t < forMs; t += 5) step(); }
};

// Counts how many separate beeps a board makes while the air runs for a while.
static int beeps(Air &air, Bell &b, uint32_t forMs) {
  int n = 0;
  bool was = b.buzzer(air.ms);
  for (uint32_t t = 0; t < forMs; t += 5) {
    air.step();
    const bool is = b.buzzer(air.ms);
    if (is && !was) n++;
    was = is;
  }
  return n;
}

int main() {
  CHECK(sizeof(Packet) == 16);

  // ---- a clean ring ----
  {
    Bell gate(4127, 0xA), house(4127, 0xB);
    Air air;
    air.boards = {&gate, &house};
    air.run(50);
    CHECK(!house.isRinging() && !house.buzzer(air.ms) && !gate.light(air.ms));
    gate.press(air.ms);
    CHECK(gate.isWaiting() && gate.light(air.ms));
    air.step();
    CHECK(house.isRinging());                       // it rings within one turn
    air.step();
    CHECK(gate.wasHeard() && gate.light(air.ms));   // and the gate knows it
    CHECK(!gate.buzzer(air.ms));                    // the gate itself stays silent
    CHECK(air.sent[RING] == 1 && air.sent[ANSWER] == 1);
    air.run(SHOW_OK_MS + 20);
    CHECK(!gate.wasHeard() && !gate.light(air.ms)); // the light goes out again
  }

  // ---- exactly three beeps, then silence ----
  {
    Bell gate(1, 0xA), house(1, 0xB);
    Air air;
    air.boards = {&gate, &house};
    air.run(20);
    gate.press(air.ms);
    CHECK(beeps(air, house, 5000) == 3);
    CHECK(!house.isRinging() && !house.buzzer(air.ms));
  }

  // ---- the first rings are lost: it still gets through, and rings once ----
  {
    Bell gate(1, 0xA), house(1, 0xB);
    Air air;
    air.boards = {&gate, &house};
    air.lose = [](const Packet &p, int n) { return p.type == RING && n < 3; };
    air.run(20);
    gate.press(air.ms);
    const int n = beeps(air, house, 5000);
    CHECK(n == 3);
    CHECK(air.sent[RING] == 4);                     // three lost, the fourth arrived, then it stopped sending
    CHECK(air.sent[ANSWER] == 1);
  }

  // ---- the answers are lost: the house hears the ring five times and rings once ----
  {
    Bell gate(1, 0xA), house(1, 0xB);
    Air air;
    air.boards = {&gate, &house};
    air.lose = [](const Packet &p, int) { return p.type == ANSWER; };
    air.run(20);
    gate.press(air.ms);
    int n = 0, chirps = 0;
    bool was = false, wasGate = false;
    for (int i = 0; i < 1200; i++) {
      air.step();
      if (house.buzzer(air.ms) && !was) n++;
      was = house.buzzer(air.ms);
      if (gate.buzzer(air.ms) && !wasGate) chirps++;
      wasGate = gate.buzzer(air.ms);
    }
    CHECK(n == 3);                                  // one ring of three beeps, not five rings
    CHECK(air.sent[RING] == TRIES && air.sent[ANSWER] == TRIES);
    CHECK(chirps == 2);                             // the gate says "nobody answered", which is wrong but safe
  }

  // ---- nobody is there ----
  {
    Bell gate(1, 0xA);
    Air air;
    air.boards = {&gate};
    air.run(20);
    gate.press(air.ms);
    air.run(RETRY_MS * TRIES - 20);
    CHECK(gate.isWaiting());
    air.run(40);
    CHECK(gate.nobodyAnswered());
    CHECK(air.sent[RING] == TRIES);
    gate.press(air.ms);                             // pressing again while it flickers starts a new ring
    CHECK(gate.isWaiting());
    air.run(RETRY_MS * TRIES + SHOW_FAIL_MS + 50);
    CHECK(!gate.isWaiting() && !gate.nobodyAnswered() && !gate.buzzer(air.ms));
    CHECK(air.sent[RING] == 2 * TRIES);
  }

  // ---- holding the button, or a bouncing button, is one ring ----
  {
    Bell gate(1, 0xA), house(1, 0xB);
    Air air;
    air.boards = {&gate, &house};
    air.lose = [](const Packet &p, int) { return p.type == ANSWER; };
    air.run(20);
    for (int i = 0; i < 20; i++) { gate.press(air.ms); air.step(); }
    CHECK(air.sent[RING] == 1);
  }

  // ---- ringing twice rings twice ----
  {
    Bell gate(1, 0xA), house(1, 0xB);
    Air air;
    air.boards = {&gate, &house};
    air.run(20);
    gate.press(air.ms);
    CHECK(beeps(air, house, 2500) == 3);
    gate.press(air.ms);
    CHECK(beeps(air, house, 2500) == 3);
    // a second press while the first ring still sounds starts the bell again
    gate.press(air.ms);
    air.run(SHOW_OK_MS + 100);
    gate.press(air.ms);
    air.step();
    CHECK(house.isRinging());
  }

  // ---- a gate board that restarts counts its rings from the start again ----
  {
    Bell house(1, 0xB);
    Air air;
    air.boards = {&house};
    air.run(20);
    Bell *gate = new Bell(1, 0xA);
    air.boards = {gate, &house};
    gate->press(air.ms);
    CHECK(beeps(air, house, 4000) == 3);
    delete gate;
    gate = new Bell(1, 0xA);                         // the same board after a power cut: ring number 1 again
    air.boards = {gate, &house};
    gate->press(air.ms);
    CHECK(beeps(air, house, 4000) == 3);            // it still rings
    delete gate;
    air.boards = {&house};
  }

  // ---- strangers ----
  {
    Bell gate(1, 0xA), house(1, 0xB), neighbour(2, 0xC);
    Air air;
    air.boards = {&gate, &house, &neighbour};
    air.run(20);
    neighbour.press(air.ms);
    air.run(RETRY_MS * TRIES + 100);
    CHECK(!house.isRinging() && !gate.isRinging()); // another house number is not ours
    CHECK(neighbour.nobodyAnswered());
    gate.press(air.ms);
    air.run(20);
    CHECK(house.isRinging() && !neighbour.isRinging());

    // rubbish from the air
    Bell alone(1, 0xD);
    Packet p = {{'C', 'B', '1'}, RING, 1, 7, 0xE, 0};
    alone.receive((const uint8_t *)&p, sizeof p - 1, 0);
    CHECK(!alone.isRinging());                      // too short
    uint8_t longer[sizeof p + 4] = {0};
    memcpy(longer, &p, sizeof p);
    alone.receive(longer, sizeof longer, 0);
    CHECK(!alone.isRinging());                      // too long
    Packet q = p;
    q.magic[2] = '2';
    alone.receive((const uint8_t *)&q, sizeof q, 0);
    CHECK(!alone.isRinging());                      // another program
    q = p;
    q.from = 0xD;
    alone.receive((const uint8_t *)&q, sizeof q, 0);
    CHECK(!alone.isRinging());                      // our own voice
    q = p;
    q.type = 99;
    alone.receive((const uint8_t *)&q, sizeof q, 0);
    CHECK(!alone.isRinging());                      // a type we do not know
    alone.receive((const uint8_t *)&p, sizeof p, 0);
    CHECK(alone.isRinging());                       // and the real thing does ring
  }

  // ---- three boards: an answer meant for one does not fool another ----
  {
    Bell gate(1, 0xA), house(1, 0xB), shed(1, 0xC);
    Air air;
    air.boards = {&gate, &house, &shed};
    // the shed never hears rings or answers to its own ring, only what is meant for the gate
    air.lose = [](const Packet &p, int) { return p.from == 0xC; };
    air.run(20);
    gate.press(air.ms);
    shed.press(air.ms);                             // both are on ring number 1
    air.run(30);
    CHECK(gate.wasHeard());
    CHECK(shed.isWaiting());                        // the answer to the gate is not an answer to the shed
    CHECK(house.isRinging());
  }

  // ---- hello: each side knows when the other is gone ----
  {
    Bell gate(1, 0xA), house(1, 0xB);
    Air air;
    air.boards = {&gate, &house};
    air.run(60000);
    CHECK(!gate.quiet(air.ms) && !house.quiet(air.ms));
    CHECK(air.sent[HELLO] >= 12 && air.sent[HELLO] <= 14);   // two boards, one hello each every 10 seconds
    air.boards = {&gate};                           // the house board loses power
    air.run(20000);                                 // its last hello is at most 10 seconds older than that
    CHECK(!gate.quiet(air.ms));
    air.run(16000);
    CHECK(gate.quiet(air.ms));
    air.run(500);                                   // start counting between two winks
    int winks = 0;
    bool was = false;
    for (int i = 0; i < 2000; i++) { air.step(); if (gate.light(air.ms) && !was) winks++; was = gate.light(air.ms); }
    CHECK(winks == 5);                              // one short wink every two seconds
    air.boards = {&gate, &house};                   // it comes back
    air.run(HELLO_MS + 100);
    CHECK(!gate.quiet(air.ms));

    Bell lonely(1, 0xF);                            // a board that never hears anyone
    CHECK(!lonely.heardYet() && gate.heardYet());
    CHECK(!lonely.quiet(1000));
    CHECK(lonely.quiet(QUIET_MS));
  }

  // ---- the clock of the board starts again from zero after 49 days ----
  {
    Bell gate(1, 0xA), house(1, 0xB);
    Air air;
    air.boards = {&gate, &house};
    air.ms = 0xFFFFFFFF - 700;                      // 0.7 seconds before it wraps
    air.run(100);
    gate.press(air.ms);
    const int n = beeps(air, house, 4000);          // the ring runs across the wrap
    CHECK(air.ms < 10000);                          // yes, we went over
    CHECK(n == 3);
    CHECK(!house.isRinging() && !gate.isWaiting() && !gate.nobodyAnswered());
    air.run(HELLO_MS + 100);
    CHECK(!gate.quiet(air.ms) && !house.quiet(air.ms));   // hellos keep going after the wrap
    gate.press(air.ms);
    CHECK(beeps(air, house, 4000) == 3);
  }

  // ---- a noisy radio: one in three messages is lost, a hundred rings ----
  {
    srand(11);
    Bell gate(1, 0xA), house(1, 0xB);
    Air air;
    air.boards = {&gate, &house};
    air.lose = [](const Packet &, int) { return rand() % 3 == 0; };
    int heard = 0, rang = 0, told = 0;
    for (int i = 0; i < 100; i++) {
      air.run(4000);
      gate.press(air.ms);
      bool r = false, ok = false;
      int b = 0;
      bool was = false;
      for (int k = 0; k < 700; k++) {
        air.step();
        r = r || house.isRinging();
        ok = ok || gate.wasHeard();
        if (house.buzzer(air.ms) && !was) b++;
        was = house.buzzer(air.ms);
      }
      if (r) rang++;
      if (ok) told++;
      if (b == 3) heard++;
      CHECK(b == 0 || b == 3);                      // never half a ring, never a double one
      if (ok) CHECK(r);                             // it never says "heard" when it was not
    }
    CHECK(rang >= 97);                              // five tries, each lost one time in three
    CHECK(told <= rang && told >= 85);
    CHECK(heard == rang);
  }

  printf(failed ? "bell: %d of %d checks failed\n" : "bell: all %d checks passed\n", failed ? failed : checks, checks);
  return failed ? 1 : 0;
}
