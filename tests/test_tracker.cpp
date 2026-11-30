//
// Created by karol on 29/11/2026.
//
#include "Tracker.h"
#include "gtest/gtest.h"


TEST(Tracker, CorrectTrackingForOneBox) {
    Box box = {1, 1, 2, 2, 4};
    std::vector<Box> boxes;
    boxes.push_back(box);
    auto* tracker = new Tracker(3, 1);
    std::vector<Track> tracks = tracker->update(boxes);

    ASSERT_EQ(tracks.size(), 1);
    ASSERT_EQ(tracks[0].id, 1);

    boxes[0].x++;
    boxes[0].y++;

    tracks = tracker->update(boxes);
    ASSERT_EQ(tracks.size(), 1);
    ASSERT_EQ(tracks[0].id, 1);

    boxes[0].x++;
    boxes[0].y++;

    tracks = tracker->update(boxes);
    ASSERT_EQ(tracks.size(), 1);
    ASSERT_EQ(tracks[0].id, 1);

}
