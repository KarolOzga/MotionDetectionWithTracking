#include <iostream>
#include <string>
#include <thread>
#include <opencv2/opencv.hpp>
#include "BackgroundModel.h"
#include "ConnectedComponents.h"
#include "Morphology.h"
#include "Tracker.h"
#include "BoundedQueue.h"

constexpr int ESC_KEY = 27;
constexpr int WORK_WIDTH = 1920;

namespace {
    cv::Scalar colorForId(int id) {
        static const cv::Scalar palette[] = {
            {0, 255, 0}, {255, 128, 0}, {0, 200, 255}, {255, 0, 255},
            {0, 255, 255}, {255, 255, 0}, {128, 0, 255}, {0, 128, 255}
        };
        return palette[id % 8];
    }
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << "\n";
        return 1;
    }
    //Converting video to monochrome to simplify calculations in future
    cv::VideoCapture cap(argv[1]); // open a video file
    if (!cap.isOpened()) {
        std::cerr << "Cannot open the file: " << argv[1] << "\n";
        return 1;
    }
    double fps = cap.get(cv::CAP_PROP_FPS);
    int delay = (fps > 0) ? static_cast<int>(1000.0 / fps) : 33;
    cv::Mat frame, gray;


    BackgroundModel background_model(0.02f, 35);
    //alpha and threshold values can be adjusted based on the video characteristics

    cv::namedWindow("Mask", cv::WINDOW_NORMAL);
    cv::namedWindow("Gray", cv::WINDOW_NORMAL);
    cv::namedWindow("Frame", cv::WINDOW_NORMAL);
    cv::resizeWindow("Frame", 960, 960);
    cv::resizeWindow("Mask", 960, 960);
    cv::resizeWindow("Gray", 960, 960);
    cv::moveWindow("Gray", 0, 0);
    cv::moveWindow("Mask", 960, 0);
    cv::moveWindow("Frame", 0, 600);

    Tracker tracker(50.0, 8);


    std::vector<cv::Mat> initialFrames;
    for (int i = 0; initialFrames.size() < 40 && cap.read(frame); ++i) {
        if (i % 6 != 0) continue;
        const double scale = static_cast<double>(WORK_WIDTH) / frame.cols;
        cv::resize(frame, frame, cv::Size(), scale, scale, cv::INTER_AREA);
        cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
        cv::GaussianBlur(gray, gray, cv::Size(5, 5), 0);
        initialFrames.push_back(gray.clone());
    }
    background_model.initialize(initialFrames);
    cap.set(cv::CAP_PROP_POS_FRAMES, 0);

    int counter = 0;
    long long totalFramesLoadingTime = 0;
    long double sum = 0;
    long long backgroundTimeSum = 0;
    long long morphologyTimeSum = 0;
    long long objectsTimeSum = 0;
    long long mergeTimeSum = 0;
    long long trackerTimeSum = 0;
    long long drawTimeSum = 0;

    int capReadTimeSum = 0;

    BoundedQueue<cv::Mat> frameQueue(4);

    std::thread reader([&]()
    {
        while (true) {
            cv::Mat f;
            if (!cap.read(f)) break;
            if (!frameQueue.push(std::move(f))) break;
        }
        frameQueue.close();
    });

    const auto loopStart = std::chrono::steady_clock::now();
    while (auto item = frameQueue.pop()) {
        cv::Mat frame = std::move(*item);
        const auto fps0 = std::chrono::steady_clock::now();
        counter += 1;
        const auto t0 = std::chrono::steady_clock::now();
        const double scale = static_cast<double>(WORK_WIDTH) / frame.cols;


        const auto loading_t0 = std::chrono::steady_clock::now();
        cv::resize(frame, frame, cv::Size(), scale, scale, cv::INTER_AREA);
        // counter += 1;

        cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);

        cv::GaussianBlur(gray, gray, cv::Size(5, 5), 0);

        const auto loading_t1 = std::chrono::steady_clock::now();
        totalFramesLoadingTime += std::chrono::duration_cast<std::chrono::microseconds>(loading_t1 - loading_t0).
            count();

        const auto background_t0 = std::chrono::steady_clock::now();
        cv::Mat mask = background_model.update(gray);
        const auto background_t1 = std::chrono::steady_clock::now();

        backgroundTimeSum += std::chrono::duration_cast<std::chrono::microseconds>(background_t1 - background_t0).
            count();

        const auto morphology_t0 = std::chrono::steady_clock::now();
        mask = Morphology::open(mask, 3);
        mask = Morphology::close(mask, 9);
        const auto morphology_t1 = std::chrono::steady_clock::now();

        morphologyTimeSum += std::chrono::duration_cast<std::chrono::microseconds>(morphology_t1 - morphology_t0).
            count();

        const auto objects_t0 = std::chrono::steady_clock::now();
        auto boxes = ConnectedComponents::findObjects(mask, 250);
        const auto objects_t1 = std::chrono::steady_clock::now();
        objectsTimeSum += std::chrono::duration_cast<std::chrono::microseconds>(objects_t1 - objects_t0).count();

        const auto mege_t0 = std::chrono::steady_clock::now();
        boxes = ConnectedComponents::mergeBoxes(boxes, 5);
        const auto mege_t1 = std::chrono::steady_clock::now();
        mergeTimeSum += std::chrono::duration_cast<std::chrono::microseconds>(mege_t1 - mege_t0).count();

        const auto tracker_t0 = std::chrono::steady_clock::now();
        const auto& tracks = tracker.update(boxes);
        const auto tracker_t1 = std::chrono::steady_clock::now();
        trackerTimeSum += std::chrono::duration_cast<std::chrono::microseconds>(tracker_t1 - tracker_t0).count();

        const auto fps1 = std::chrono::steady_clock::now();
        const double t = std::chrono::duration_cast<std::chrono::microseconds>(fps1 - fps0).count();
        sum += t;

        const auto draw_t0 = std::chrono::steady_clock::now();
        const auto t1 = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
        cv::putText(frame, cv::format("%.1f ms", ms), cv::Point(10, 60),
                    cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(255, 255, 255), 2);

        int confirmed = 0;
        //vis
        for (const auto& t : tracks) {
            if (t.hits < 3) continue;
            confirmed++;
            const cv::Scalar color = colorForId(t.id);


            for (size_t i = 1; i < t.trail.size(); ++i) {
                cv::line(frame, t.trail[i - 1], t.trail[i], color, 2);
            }


            cv::rectangle(frame, cv::Rect(t.box.x, t.box.y, t.box.width, t.box.height), color, 2);


            const std::string label = "ID " + std::to_string(t.id);
            int baseline = 0;
            const cv::Size textSize =
                cv::getTextSize(label, cv::FONT_HERSHEY_SIMPLEX, 0.6, 2, &baseline);
            const int labelY = std::max(t.box.y, textSize.height + 6);
            cv::rectangle(frame,
                          cv::Rect(t.box.x, labelY - textSize.height - 6, textSize.width + 8, textSize.height + 8),
                          color, cv::FILLED);
            cv::putText(frame, label, cv::Point(t.box.x + 4, labelY - 3),
                        cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 0, 0), 2);
        }
        cv::putText(frame, "Tracked: " + std::to_string(confirmed), cv::Point(10, 30),
                    cv::FONT_HERSHEY_SIMPLEX, 0.9, cv::Scalar(255, 255, 255), 2);
        //vis

        for (const auto& box : boxes) {
            cv::rectangle(frame, cv::Rect(box.x, box.y, box.width, box.height), cv::Scalar(0, 255, 0), 2);
        }

        const auto draw_t1 = std::chrono::steady_clock::now();
        drawTimeSum += std::chrono::duration_cast<std::chrono::microseconds>(draw_t1 - draw_t0).count();

        cv::imshow("Gray", gray);
        cv::imshow("Mask", mask);
        cv::imshow("Frame", frame);
        if (cv::waitKey(delay) == ESC_KEY) {
            frameQueue.close();
            break;
        };
    }
    reader.join();

    const double totalMs = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - loopStart).count();

    std::cout << "End-to-end FPS: " << 1000.0 * counter / totalMs << "\n";
    std::cout << 1000000* counter / sum << " fps" << std::endl;
    std::cout << "Average frames loading time: " << totalFramesLoadingTime / counter << " us" << std::endl;
    std::cout << "Average draw time: " << drawTimeSum / counter << " us" << std::endl;
    std::cout << "Background average time: " << backgroundTimeSum / counter << " us" << std::endl;
    std::cout << "Objects average time: " << objectsTimeSum / counter << " us" << std::endl;
    std::cout << "Morphology average time: " << morphologyTimeSum / counter << " us" << std::endl;
    std::cout << "Merge average time: " << mergeTimeSum / counter << " us" << std::endl;
    std::cout << "Tracker average time: " << trackerTimeSum / counter << " us" << std::endl;

}
