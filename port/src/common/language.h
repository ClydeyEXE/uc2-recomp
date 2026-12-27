#pragma once
#include <cstdint>
#include <string>

// The console's language, which the game takes its text, speech and films from, and the port's own text in it. Both stay
// what they were at the start: the game asks for its language then only
namespace uc::language {

enum Setting : uint32_t { kAuto, kEnglish, kGerman, kFrench, kItalian, kSpanish, kCount };  // Options::language

uint32_t Now();      // kEnglish to kSpanish
uint32_t Console();  // the same as an XC_LANGUAGE number
// the port's text, by its English: itself for English, or when there is none. What follows a | only tells two apart
std::string Text(const std::string& english);
std::string Guest(const std::string& utf8);  // as the game's fonts have it, Windows-1252

}  // namespace uc::language
