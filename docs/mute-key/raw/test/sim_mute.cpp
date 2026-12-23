// The words of Mute Key as a program on a computer: type the commands the board takes, and read its answers.
//   g++ -std=c++17 sim_mute.cpp -o sim_mute && ./sim_mute
// With a file of commands it prints each one after "> ", which is how test/talk.txt was made:
//   ./sim_mute < commands.txt
#include <cstdio>
#include <cstring>

#include "../firmware/mute_key/mute_logic.h"

int main() {
  mutekey::Settings set;
  set.defaults();
  static char line[256], reply[mutekey::REPLY_ROOM];
  while (fgets(line, sizeof line, stdin)) {
    line[strcspn(line, "\r\n")] = 0;
    mutekey::Text t(reply, sizeof reply);
    mutekey::command(line, set, t, "0.1");
    printf("> %s\n%s", line, reply);
  }
  return 0;
}
