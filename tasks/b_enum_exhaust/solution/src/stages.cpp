#include "parcel.hpp"

std::string stage_name(Stage stage) {
    switch (stage) {
        case Stage::Received:
            return "received";
        case Stage::Sorted:
            return "sorted";
        case Stage::InTransit:
            return "in transit";
        case Stage::Delivered:
            return "delivered";
        case Stage::Returned:
            return "returned";
        case Stage::Held:
            return "held";
    }
    return "";
}

bool is_final(Stage stage) {
    switch (stage) {
        case Stage::Received:
        case Stage::Sorted:
        case Stage::InTransit:
        case Stage::Held:
            return false;
        case Stage::Delivered:
        case Stage::Returned:
            break;
    }
    return true;
}

Stage next_stage(Stage stage) {
    switch (stage) {
        case Stage::Received:
            return Stage::Sorted;
        case Stage::Sorted:
            return Stage::InTransit;
        case Stage::InTransit:
            return Stage::Delivered;
        case Stage::Delivered:
        case Stage::Returned:
            break;
        case Stage::Held:
            return Stage::Sorted;
    }
    return stage;
}

int max_days(Stage stage) {
    int days = 0;
    switch (stage) {
        case Stage::Received:
            days = 1;
            break;
        case Stage::Sorted:
            days = 2;
            break;
        case Stage::InTransit:
            days = 5;
            break;
        case Stage::Delivered:
        case Stage::Returned:
            break;
        case Stage::Held:
            days = 10;
            break;
    }
    return days;
}
