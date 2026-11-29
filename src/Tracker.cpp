//
// Created by karol on 29/11/2026.
//

#include "Tracker.h"
#include <algorithm>
#include <cmath>
#include <opencv2/core/types.hpp>


namespace {
    constexpr size_t MAX_TRAIL_LENGTH = 50;

    cv::Point2f centerOf(const Box& b) {
        return {b.x + b.width / 2.0f, b.y + b.height / 2.0f};
    }

    double distance(const cv::Point2f& a, const cv::Point2f& b) {
        return std::hypot((a.x - b.x), (a.y - b.y));
    }
}

Tracker::Tracker(const double maxDistance, const int maxMissed) : maxDistance_(maxDistance), maxMissed_(maxMissed) {
}


const std::vector<Track>& Tracker::update(const std::vector<Box>& detections) {
    struct Pair {
        size_t track;
        size_t det;
        double dist;
    };
    std::vector<Pair> pairs = {};
    for (size_t i = 0; i < detections.size(); ++i) {
        const Box& currentBox = detections[i];
        for (size_t j = 0; j < tracks_.size(); j++) {
            const Box& previousBox = tracks_[j].box;
            double dst = distance(centerOf(currentBox), centerOf(previousBox));
            if (dst < maxDistance_) {
                Pair pair = {j, i, dst};
                pairs.push_back(pair);
            }
        }
    }
    std::sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) { return a.dist < b.dist; });

    std::vector<char> trackUsed(tracks_.size(), 0);
    std::vector<char> detUsed(detections.size(), 0);

    for (const auto& pair : pairs) {
        if (trackUsed[pair.track] || detUsed[pair.det]) continue;
        trackUsed[pair.track] = 1;
        detUsed[pair.det] = 1;

        Track& track = tracks_[pair.track];
        track.box = detections[pair.det];
        track.center = centerOf(track.box);
        track.missed = 0;
        track.hits++;
        track.trail.emplace_back(cvRound(track.center.x), cvRound(track.center.y));
    }

    for (size_t i = 0; i < trackUsed.size(); ++i) {
        if (trackUsed[i]) continue;
        tracks_[i].missed++;
    }

    tracks_.erase(std::remove_if(tracks_.begin(), tracks_.end(),
              [this](const Track& t) { return t.missed > maxMissed_; }),
              tracks_.end());

    for (size_t i = 0; i < detUsed.size(); ++i) {
        if (detUsed[i]) continue;
        Track newTrack;
        newTrack.box = detections[i];
        newTrack.center = centerOf(newTrack.box);
        newTrack.id = nextId_++;
        newTrack.trail.emplace_back(cvRound(newTrack.center.x), cvRound(newTrack.center.y));
        tracks_.push_back(newTrack);
    }

    for (auto & track : tracks_) {
        if (track.trail.size() > MAX_TRAIL_LENGTH) track.trail.erase(track.trail.begin());
    }



    return tracks_;
}
