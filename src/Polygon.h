#ifndef POLYGON_H
#define POLYGON_H

#include <opencv2/opencv.hpp>
#include <vector>

struct Polygon {
    std::vector<cv::Point> points;
};

#endif // POLYGON_H
