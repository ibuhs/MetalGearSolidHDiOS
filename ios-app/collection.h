// Going from one game of the collection to another from the in-game settings. The collection's own
// menu leads to Metal Gear Solid 2 and 3; Peace Walker is on the second disc.
#pragma once

#include <vector>

namespace collection {

struct Choice {
  const char* title;
  const char* program;  // a name of title_switch.h
};

// What can be started now, apart from the program that runs.
std::vector<Choice> Choices();

// Ends the running program and starts `program`.
void Start(const char* program);

}  // namespace collection
