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
constexpr int WORK_WIDTH = 960;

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
    // cv::VideoWriter writer;
    while (auto item = frameQueue.pop()) {
        cv::Mat frame = std::move(*item);
        const auto fps0 = std::chrono::steady_clock::now();
        const auto t0 = std::chrono::steady_clock::now();
        const double scale = static_cast<double>(WORK_WIDTH) / frame.cols;


        cv::resize(frame, frame, cv::Size(), scale, scale, cv::INTER_AREA);

        cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);

        cv::GaussianBlur(gray, gray, cv::Size(5, 5), 0);



        cv::Mat mask = background_model.update(gray);


        mask = Morphology::open(mask, 3);
        mask = Morphology::close(mask, 9);



        auto boxes = ConnectedComponents::findObjects(mask, 250);


        boxes = ConnectedComponents::mergeBoxes(boxes, 5);


        const auto& tracks = tracker.update(boxes);


        const auto draw_t0 = std::chrono::steady_clock::now();
        const auto t1 = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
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
        //
        // if (!writer.isOpened()) {
        //     writer.open("demo.mp4", cv::VideoWriter::fourcc('m', 'p', '4', 'v'), 20, frame.size());
        // }
        // writer.write(frame);

        cv::imshow("Gray", gray);
        cv::imshow("Mask", mask);
        cv::imshow("Frame", frame);
        if (cv::waitKey(delay) == ESC_KEY) {
            frameQueue.close();
            break;
        };
    }
    reader.join();

}
