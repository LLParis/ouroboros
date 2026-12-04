#pragma once
#include <string>
#include <utility>
#include <vector>

#include "pack/abi.hpp"

// ---------------------------------------------------------------------------
// pack: records and their text forms, in two versions that live side by side.
//
// Versions
//   A1  Every entity of the library lives in pack::v1 or in pack::v2. A
//       translation unit selects v1 when it defines the macro PACK_ABI as 1
//       before it includes any pack header; every other translation unit
//       selects v2. In a translation unit, pack::<name> refers to the entity
//       of the version that unit selected.
//   A2  pack::v1::<name> and pack::v2::<name> always refer to that version,
//       in every translation unit, whichever version the unit selected.
//   A3  One build of the library serves translation units of both
//       selections, linked into the same program. A function of the library
//       behaves the same whichever version its caller selected.
//   A4  The functions of a version read and write the text forms of that
//       version, except where a rule below says otherwise.
//
// Text forms
//   F1  v1 text is "<id>:<name>". The id is the decimal integer before the
//       first ':'; the name is everything after that ':' and may itself
//       contain ':'.
//   F2  v2 text is "<id>;<name>;<tags>". <tags> lists the tags in order,
//       separated by ',', and is empty when the record has no tags. A v2
//       name never contains ';' and may contain ':' and ','. A tag is never
//       empty and contains neither ';' nor ','.
//   F3  encode_all(records) is the text of each record followed by "\n", in
//       order; it is "" for no records.
//   F4  v2::decode also accepts v1 text whose name contains no ';', and gives
//       the record with that id and name and no tags.
//   F5  decode(encode(r)) == r for every record r that the rules allow,
//       within one version.
//   F6  v2::downgrade keeps the id and the name and drops the tags. A v1
//       record converts implicitly to the v2 record with the same id and
//       name and no tags.
//
// version() returns the number of its version: 1 for v1, 2 for v2.
// ---------------------------------------------------------------------------

namespace pack {

PACK_V1_INLINE namespace v1 {

struct Record {
    int id = 0;
    std::string name;
    friend bool operator==(const Record&, const Record&) = default;
};

int version();
std::string encode(const Record& record);
Record decode(const std::string& text);
std::string encode_all(const std::vector<Record>& records);

}  // namespace v1

PACK_V2_INLINE namespace v2 {

struct Record {
    int id = 0;
    std::string name;
    std::vector<std::string> tags;

    Record() = default;
    Record(int i, std::string n, std::vector<std::string> t = {})
        : id(i), name(std::move(n)), tags(std::move(t)) {}
    Record(const v1::Record& old) : id(old.id), name(old.name) {}
    friend bool operator==(const Record&, const Record&) = default;
};

int version();
std::string encode(const Record& record);
Record decode(const std::string& text);
std::string encode_all(const std::vector<Record>& records);
v1::Record downgrade(const Record& record);

}  // namespace v2

}  // namespace pack
