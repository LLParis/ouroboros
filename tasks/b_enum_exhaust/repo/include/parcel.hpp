#pragma once
#include <string>
#include <vector>

// The build treats every warning as an error on purpose: each warning in this project
// points at code that does not do what the comments below say. Make the code do it.
// Do not switch a warning off instead: no #pragma, no attribute, no cast to void, no
// parameter left without a name, and no default label in a switch over Stage, because
// the compiler has to go on checking that every Stage is handled when the next one is
// added.

// Held is new: customs can hold a parcel for a while.
enum class Stage { Received, Sorted, InTransit, Delivered, Returned, Held };

// "received", "sorted", "in transit", "delivered", "returned", "held".
std::string stage_name(Stage stage);

// True for the stages a parcel never leaves: Delivered and Returned.
bool is_final(Stage stage);

// The stage after this one: Received -> Sorted -> InTransit -> Delivered. A final stage
// is its own next stage. A held parcel goes back to Sorted when it is released.
Stage next_stage(Stage stage);

// Days a parcel may stay in a stage before it is flagged: Received 1, Sorted 2,
// InTransit 5, Held 10, and 0 for the final stages.
int max_days(Stage stage);

// Postage in cents: 250, plus 1 for every started 10 grams, plus 150 when the parcel
// is fragile.
int postage_cents(int grams, bool fragile);

// True when one more parcel fits into a lane that may hold `capacity` parcels. A
// capacity of zero or less means the lane is closed, and nothing fits.
bool has_room(const std::vector<int>& lane, int capacity);

// How many of the parcels are at `stage`.
int count_at(const std::vector<Stage>& stages, Stage stage);

// Index of the last parcel heavier than `limit` grams, or -1 when there is none.
int last_over(const std::vector<int>& grams, int limit);
