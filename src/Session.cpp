#include "Session.h"
#include <algorithm>
#include <functional>

bool SessionState::operator==(const SessionState& other) const {
    if (lines.size() != other.lines.size()) return false;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].p1 != other.lines[i].p1) return false;
        if (lines[i].p2 != other.lines[i].p2) return false;
    }
    if (polygons.size() != other.polygons.size()) return false;
    for (size_t i = 0; i < polygons.size(); ++i) {
        if (polygons[i].points.size() != other.polygons[i].points.size()) return false;
        for (size_t j = 0; j < polygons[i].points.size(); ++j) {
            if (polygons[i].points[j] != other.polygons[i].points[j]) return false;
        }
    }
    if (calibration.p1 != other.calibration.p1) return false;
    if (calibration.p2 != other.calibration.p2) return false;
    if (calibration.realLength != other.calibration.realLength) return false;
    return true;
}

Session::Session() : path_to_img("/home/alexandr/WorkSpace/GitHub/MeasureTool/images/Original.png") {
    orig_img = cv::imread(path_to_img.toStdString());
    if (!orig_img.empty() && std::min(orig_img.cols, orig_img.rows) < 1000)
        cv::resize(orig_img, orig_img, cv::Size(orig_img.cols * 2, orig_img.rows * 2));
}

Session::Session(const QString& path_) : path_to_img(path_){
    orig_img = cv::imread(path_.toStdString());
    if (!orig_img.empty() && std::min(orig_img.cols, orig_img.rows) < 1000)
        cv::resize(orig_img, orig_img, cv::Size(orig_img.cols * 2, orig_img.rows * 2));
}

bool Session::loadImage(const QString& fullPath) {
    if (fullPath.isEmpty()) return false;
    if (!QFileInfo::exists(fullPath)) return false;

    cv::Mat loaded = cv::imread(fullPath.toStdString());
    if (loaded.empty()) return false;

    lines.clear();
    polygons.clear();
    calibration = Calibration{};

    path_to_img = fullPath;
    orig_img = std::move(loaded);
    if (std::min(orig_img.cols, orig_img.rows) < 1000)
        cv::resize(orig_img, orig_img, cv::Size(orig_img.cols * 2, orig_img.rows * 2));
    return true;
}

bool Session::loadSession(const QString& fullPath) {
    if (fullPath.isEmpty()) return false;
    if (!QFileInfo::exists(fullPath)) return false;

    nlohmann::json jo;
    try {
        std::ifstream file(fullPath.toStdString());
        if (!file.is_open()) return false;
        file >> jo;
    } catch (const std::exception &) {
        return false;
    }

    if (!jo.is_object()) return false;

    QString newPathToImg = QString::fromStdString(jo.value("path_to_image", std::string{}));
    if (newPathToImg.isEmpty()) return false;
    if (!QFileInfo::exists(newPathToImg)) return false;

    cv::Mat loaded = cv::imread(newPathToImg.toStdString());
    if (loaded.empty()) return false;

    lines.clear();
    polygons.clear();
    calibration = Calibration{};

    path_to_img = newPathToImg;
    orig_img = std::move(loaded);
    if (std::min(orig_img.cols, orig_img.rows) < 1000)
        cv::resize(orig_img, orig_img, cv::Size(orig_img.cols * 2, orig_img.rows * 2));

    if (jo.contains("calibration")) {
        const auto &cal = jo["calibration"];
        if (cal.contains("p1")) {
            calibration.p1 = cv::Point(cal["p1"].value("x", 0), cal["p1"].value("y", 0));
            calibration.p2 = cv::Point(cal["p2"].value("x", 0), cal["p2"].value("y", 0));
        }
        calibration.realLength = cal.value("realLength", 0.0);
    }

    if (jo.contains("lines")) {
        for (const auto &l : jo["lines"]) {
            Line obj;
            obj.p1 = cv::Point(l["p1"].value("x", 0), l["p1"].value("y", 0));
            obj.p2 = cv::Point(l["p2"].value("x", 0), l["p2"].value("y", 0));
            lines.push_back(obj);
        }
    }

    if (jo.contains("polygons")) {
        for (const auto &p : jo["polygons"]) {
            if (!p.contains("points")) continue;
            Polygon poly;
            for (const auto &pt : p["points"])
                poly.points.push_back(cv::Point(pt.value("x", 0), pt.value("y", 0)));
            if (poly.points.size() >= 3)
                polygons.push_back(poly);
        }
    }

    return true;
}

bool Session::saveSession(const QString& fullPath) const {
    if (fullPath.isEmpty()) return false;
    if (!QFileInfo(fullPath).dir().exists()) return false;

    nlohmann::json jo;
    jo["path_to_image"] = path_to_img.toStdString();

    jo["calibration"]["p1"]["x"] = calibration.p1.x;
    jo["calibration"]["p1"]["y"] = calibration.p1.y;
    jo["calibration"]["p2"]["x"] = calibration.p2.x;
    jo["calibration"]["p2"]["y"] = calibration.p2.y;
    jo["calibration"]["realLength"] = calibration.realLength;

    jo["lines"] = nlohmann::json::array();
    for (const auto &l : lines) {
        nlohmann::json line;
        line["p1"]["x"] = l.p1.x;
        line["p1"]["y"] = l.p1.y;
        line["p2"]["x"] = l.p2.x;
        line["p2"]["y"] = l.p2.y;
        jo["lines"].push_back(line);
    }

    jo["polygons"] = nlohmann::json::array();
    for (const auto &poly : polygons) {
        nlohmann::json p;
        p["points"] = nlohmann::json::array();
        for (const auto &pt : poly.points)
            p["points"].push_back({{"x", pt.x}, {"y", pt.y}});
        jo["polygons"].push_back(p);
    }

    std::ofstream file(fullPath.toStdString());
    if (!file.is_open()) return false;
    file << jo.dump(4);
    return file.good();
}

void Session::addCalibration(QPointF p1q, QPointF p2q, double rl) {
    calibration.p1 = cv::Point(p1q.x(), p1q.y());
    calibration.p2 = cv::Point(p2q.x(), p2q.y());
    calibration.realLength = rl;
}

void Session::addLine(QPointF p1q, QPointF p2q) {
    Line l;
    l.p1 = cv::Point(p1q.x(), p1q.y());
    l.p2 = cv::Point(p2q.x(), p2q.y());
    lines.push_back(l);
}

void Session::addPolygon(const QVector<QPointF>& points) {
    if (points.size() < 3) return;
    Polygon polygon;
    for (const auto &p : points)
        polygon.points.push_back(cv::Point(p.x(), p.y()));
    polygons.push_back(polygon);
}

void Session::delObjects(const QList<int>& indices) {
    if (indices.isEmpty()) return;
    QList<int> sorted = indices;
    std::sort(sorted.begin(), sorted.end(), std::greater<int>());

    int nLines = (int)lines.size();

    for (int idx : sorted) {
        if (idx == 0) {
            calibration = Calibration{};
        } else if (idx >= 1 && idx <= nLines) {
            int i = idx - 1;
            if (i >= 0 && i < (int)lines.size()) lines.erase(lines.begin() + i);
        } else {
            int i = idx - nLines - 1;
            if (i >= 0 && i < (int)polygons.size()) polygons.erase(polygons.begin() + i);
        }
    }
}

void Session::delAllObjects(){
    lines.clear();
    polygons.clear();
    calibration = Calibration{};
}

SessionState Session::snapshot() const {
    SessionState st;
    st.lines = lines;
    st.polygons = polygons;
    st.calibration = calibration;
    return st;
}

void Session::restoreState(const SessionState& state) {
    lines = state.lines;
    polygons = state.polygons;
    calibration = state.calibration;
}

void Session::moveCalibrationPoint(int pointIdx, QPointF pos) {
    cv::Point p((int)pos.x(), (int)pos.y());
    if (pointIdx == 0) calibration.p1 = p;
    else if (pointIdx == 1) calibration.p2 = p;
}

void Session::moveLinePoint(int lineIdx, int pointIdx, QPointF pos) {
    if (lineIdx < 0 || lineIdx >= (int)lines.size()) return;
    cv::Point p((int)pos.x(), (int)pos.y());
    if (pointIdx == 0) lines[lineIdx].p1 = p;
    else if (pointIdx == 1) lines[lineIdx].p2 = p;
}

void Session::movePolygonPoint(int polyIdx, int pointIdx, QPointF pos) {
    if (polyIdx < 0 || polyIdx >= (int)polygons.size()) return;
    if (pointIdx < 0 || pointIdx >= (int)polygons[polyIdx].points.size()) return;
    polygons[polyIdx].points[pointIdx] = cv::Point((int)pos.x(), (int)pos.y());
}

std::vector<QString> Session::getObjects() const {
    std::vector<QString> objects;

    if (calibration.realLength > 0)
        objects.push_back(QString("Calibration: %1 cm").arg(calibration.realLength, 0, 'f', 2));
    else
        objects.push_back("Calibration: —");

    double ppm = pixelsPerCm();
    for (int i = 0; i < (int)lines.size(); ++i) {
        if (ppm <= 0)
            objects.push_back(QString("Line %1: —").arg(i));
        else
            objects.push_back(QString("Line %1: %2 cm").arg(i).arg(lineLengthCm(lines[i]), 0, 'f', 2));
    }
    for (int i = 0; i < (int)polygons.size(); ++i) {
        if (ppm <= 0)
            objects.push_back(QString("Polygon %1: —").arg(i));
        else
            objects.push_back(QString("Polygon %1: %2 cm²").arg(i).arg(polygonAreaCm2(polygons[i]), 0, 'f', 2));
    }
    return objects;
}

cv::Mat Session::getOrigMat() const {
    return orig_img;
}

double Session::pixelsPerCm() const {
    if (calibration.realLength <= 0.0) return 0.0;
    double calibPix = std::hypot(calibration.p2.x - calibration.p1.x,
                                 calibration.p2.y - calibration.p1.y);
    if (calibPix <= 0.0) return 0.0;
    return calibPix / calibration.realLength;
}

double Session::lineLengthCm(const Line& l) const {
    double ppm = pixelsPerCm();
    if (ppm <= 0.0) return 0.0;
    double pixLen = std::hypot(l.p2.x - l.p1.x, l.p2.y - l.p1.y);
    return pixLen / ppm;
}

double Session::polygonAreaCm2(const Polygon& p) const {
    double ppm = pixelsPerCm();
    if (ppm <= 0.0 || p.points.size() < 3) return 0.0;

    double areaPix = 0.0;
    int n = static_cast<int>(p.points.size());
    for (int i = 0; i < n; ++i) {
        const auto &a = p.points[i];
        const auto &b = p.points[(i + 1) % n];
        areaPix += a.x * b.y - b.x * a.y;
    }
    areaPix = std::abs(areaPix) / 2.0;
    return areaPix / (ppm * ppm);
}
