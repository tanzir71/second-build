// Ad Stop settings. Change what you need, then put the program on the board again.
// The DNS services and the address of the list can also be changed on the page.
#pragma once

// The two DNS services that get the questions for names that are not stopped.
// 1.1.1.1 is Cloudflare, 9.9.9.9 is Quad9. They see which names your home asks for.
#define DNS_ONE "1.1.1.1"
#define DNS_TWO "9.9.9.9"

// The big list. A hosts file, a list with one name on a line, or lines like ||ads.example.com^
// This one is the "unified hosts" list by Steven Black, MIT licence, about 92,000 names.
#define LIST_URL "https://raw.githubusercontent.com/StevenBlack/hosts/master/hosts"

// The board fetches the list again after this many days. 0 means never by itself.
#define LIST_EVERY_DAYS 7

// A download with fewer names than this is not a list, but an error page. It is thrown away.
#define LIST_AT_LEAST 100

// Browsers and iPhones ask for three special names to find out whether they may go round this DNS server.
// With 1 the board answers "no such name", which tells them to stay. With 0 it passes the question on.
#define KEEP_BROWSERS_HERE 1

// Room for your own two lists, in letters. 1500 is about 60 names each.
#define MINE_ROOM 1500

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
