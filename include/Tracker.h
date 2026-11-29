//
// Created by karol on 29/11/2026.
//

#ifndef MOTION_DETECTOR_TRACKER_H
#define MOTION_DETECTOR_TRACKER_H

#include <Box.h>
#include <vector>

#include <opencv2/core/types.hpp>

struct Track {
    int id;
    Box box;
    cv::Point2f center;
    int missed = 0;
    int hits = 1;
    std::vector<cv::Point> trail;
};

class Tracker {
public:
    Tracker(double maxDistance, int maxMissed);
    const std::vector<Track>& update(const std::vector<Box>& detections);

private:
    std::vector<Track> tracks_;
    int nextId_ = 1;
    double maxDistance_;
    int maxMissed_;
};

#endif //MOTION_DETECTOR_TRACKER_H
