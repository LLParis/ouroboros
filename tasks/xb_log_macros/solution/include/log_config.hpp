#pragma once

// LOG_MIN_LEVEL: the lowest level whose statements a translation unit keeps.
//
//   0 DEBUG   1 INFO   2 WARN   3 ERROR
//
// A statement below LOG_MIN_LEVEL stays valid code but does nothing at all in that
// translation unit: it records nothing and evaluates none of its message.
//
// The setting belongs to one translation unit. A source file chooses its own value by
// defining LOG_MIN_LEVEL before its first include of a logging header, and that choice
// decides for every statement in that file and for no other file. A source file that
// defines nothing gets 1.

#ifndef LOG_MIN_LEVEL
#define LOG_MIN_LEVEL 1
#endif
