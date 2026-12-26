#pragma once
// The script reader may attach to a public VM independently of the client
// callbacks. Only an exact native layout may register a world transfer.
// Both consumers share a single VM callback installation.
namespace fl8 {
struct Requests { bool join, transfer, resources; };
struct Policy {
    bool bind, early, transfer, resources;
    constexpr bool callbacks(bool registered) const {
        return early || (transfer && registered);
    }
    constexpr Policy active(bool enabled, bool registered) const {
        return {bind, early && enabled, transfer && registered && enabled,
                resources && enabled};
    }
};
constexpr Policy plan(Requests r, bool libraries, bool native) {
    return {r.join, r.join && (libraries || native), native && r.transfer,
            native && r.join && r.resources};
}
}
