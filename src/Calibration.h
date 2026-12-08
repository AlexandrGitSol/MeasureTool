#ifndef CALIBRATION_H
#define CALIBRATION_H

#include <opencv2/opencv.hpp>

struct Calibration {
    cv::Point p1;
    cv::Point p2;
    double realLength = 0.0;
};

#endif // CALIBRATION_H
