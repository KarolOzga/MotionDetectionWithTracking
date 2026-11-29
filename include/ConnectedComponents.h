//
// Created by karol on 21/11/2026.
//
#pragma once
#ifndef MOTION_DETECTOR_CONNECTEDCOMPONENTS_H
#define MOTION_DETECTOR_CONNECTEDCOMPONENTS_H
#include <vector>
#include <opencv2/core.hpp>
#include <Box.h>


namespace ConnectedComponents {
    std::vector<Box> findObjects(const cv::Mat& mask, int minArea);
    std::vector<Box> mergeBoxes(const std::vector<Box>& boxes, int mergeDistance);
};


#endif //MOTION_DETECTOR_CONNECTEDCOMPONENTS_H
