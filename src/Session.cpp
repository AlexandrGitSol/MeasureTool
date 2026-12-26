#include "Session.h"

Session::Session() : path_to_img("/home/alexandr/Images/2023_Obsidian_logo.svg.png"){

    img = cv::imread("/home/alexandr/Images/2023_Obsidian_logo.svg.png");
    if (std::min(img.cols, img.rows) < 1000) cv::resize(img, img, cv::Size(img.cols * 2, img.rows * 2));
    orig_img = img.clone();
}

Session::Session(const QString& path_) : path_to_img(path_){
    img = cv::imread(path_.toStdString());
    if (std::min(img.cols, img.rows) < 1000) cv::resize(img, img, cv::Size(img.cols * 2, img.rows * 2));
    orig_img = img.clone();

}

bool Session::loadImage(const QString& fullPath) {
    if (fullPath.isEmpty()) return false;                              // + пустой путь
    if (!QFileInfo::exists(fullPath)) return false;                    // + файла нет

    cv::Mat loaded = cv::imread(fullPath.toStdString());
    if (loaded.empty()) return false;                                  // + не читается / не картинка

    // Полный сброс состояния сессии
    lines.clear();
    polygons.clear();
    calibration = Calibration{};
    selectedobject = -1;

    path_to_img = fullPath;
    img = std::move(loaded);
    if (std::min(img.cols, img.rows) < 1000)
        cv::resize(img, img, cv::Size(img.cols * 2, img.rows * 2));
    orig_img = img.clone();
    return true;
}

bool Session::saveImage(const QString& fullPath) {
    if (fullPath.isEmpty()) return false;                              // + пустой путь
    if (img.empty()) return false;                                     // + нечего сохранять
    if (!QFileInfo(fullPath).dir().exists()) return false;             // + папки нет

    selectedobject = -1;
    renderImage();

    try {                                                              // + imwrite может бросить cv::Exception
        return cv::imwrite(fullPath.toStdString(), img);
    } catch (const cv::Exception &) {
        return false;
    }
}

bool Session::loadSession(const QString& fullPath) {
    if (fullPath.isEmpty()) return false;                              // + пустой путь
    if (!QFileInfo::exists(fullPath)) return false;                    // + файла нет

    nlohmann::json jo;
    try {
        std::ifstream file(fullPath.toStdString());
        if (!file.is_open()) return false;
        file >> jo;
    } catch (const std::exception &) {
        return false;   // битый JSON
    }

    if (!jo.is_object()) return false;                                 // + не тот JSON (массив/число/строка)

    // Загружаем картинку; без неё сессия бессмысленна
    QString newPathToImg = QString::fromStdString(jo.value("path_to_image", std::string{}));
    if (newPathToImg.isEmpty()) return false;                          // + в JSON нет пути к картинке
    if (!QFileInfo::exists(newPathToImg)) return false;                // + картинка не найдена (перенос на другую машину)

    cv::Mat loaded = cv::imread(newPathToImg.toStdString());
    if (loaded.empty()) return false;

    // Полный сброс перед загрузкой
    lines.clear();
    polygons.clear();
    calibration = Calibration{};
    selectedobject = -1;

    path_to_img = newPathToImg;
    img = std::move(loaded);
    if (std::min(img.cols, img.rows) < 1000)
        cv::resize(img, img, cv::Size(img.cols * 2, img.rows * 2));
    orig_img = img.clone();

    // Калибровка (старые сессии без realLength не падают — .value с дефолтом)
    if (jo.contains("calibration")) {
        const auto &cal = jo["calibration"];
        if (cal.contains("p1")) {
            calibration.p1 = cv::Point(cal["p1"].value("x", 0), cal["p1"].value("y", 0));
            calibration.p2 = cv::Point(cal["p2"].value("x", 0), cal["p2"].value("y", 0));
        }
        calibration.realLength = cal.value("realLength", 0.0);
    }

    // Линии
    if (jo.contains("lines")) {
        for (const auto &l : jo["lines"]) {
            Line obj;
            obj.p1 = cv::Point(l["p1"].value("x", 0), l["p1"].value("y", 0));
            obj.p2 = cv::Point(l["p2"].value("x", 0), l["p2"].value("y", 0));
            lines.push_back(obj);
        }
    }

    // Полигоны (может не быть в старых сессиях)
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

    renderImage();
    return true;
}

bool Session::saveSession(const QString& fullPath) const {
    if (fullPath.isEmpty()) return false;                              // + пустой путь
    if (!QFileInfo(fullPath).dir().exists()) return false;             // + папки нет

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

    std::ofstream file(fullPath.toStdString());                        // изменено: без QDir::filePath
    if (!file.is_open()) return false;
    file << jo.dump(4);
    return file.good();
}

void Session::addCalibration(QPointF p1q, QPointF p2q, double rl) {
    calibration.p1 = cv::Point(p1q.x(), p1q.y());
    calibration.p2 = cv::Point(p2q.x(), p2q.y());
    calibration.realLength = rl;
}

void Session::delObject(int ind) {
    if (ind < 0) return;

    int nLines = static_cast<int>(lines.size());
    if (ind < nLines) {
        lines.erase(lines.begin() + ind);
    } else {
        int polyInd = ind - nLines;
        if (polyInd >= static_cast<int>(polygons.size())) return;
        polygons.erase(polygons.begin() + polyInd);
    }

    selectedobject = -1;
    renderImage();
}

void Session::renderImage() {
    img = orig_img.clone();

    auto format = [](double val) -> std::string {
        char buf[32];
        snprintf(buf, sizeof(buf), "%.2f", val);
        return std::string(buf);
    };
    auto textPos = [](const cv::Point& p1, const cv::Point& p2) -> cv::Point {
        cv::Point center = (p1 + p2) / 2;
        cv::Point dir = p2 - p1;
        cv::Point perp(-dir.y, dir.x);
        double len = std::sqrt(perp.x * perp.x + perp.y * perp.y);
        if (len > 1e-5) {
            perp.x = static_cast<int>(perp.x / len * 15);
            perp.y = static_cast<int>(perp.y / len * 15);
        }
        if (std::abs(dir.x) > std::abs(dir.y))
            return cv::Point(center.x, center.y - 15);
        else
            return cv::Point(center.x + 15, center.y);
    };

    const int minSide = std::min(img.rows, img.cols);
    const int lineThickness = std::max(1, 2 * minSide / 500);
    const int polyThickness = std::max(1, lineThickness * 3 / 4);
    const double fontScale = 0.5 * minSide / 800;
    const int textThickness = std::max(1, 2 * minSide / 1400);

    if (calibration.realLength != 0) {
        cv::line(img, calibration.p1, calibration.p2, cv::Scalar(200, 50, 0), lineThickness, cv::LINE_AA);
        cv::putText(img, format(calibration.realLength) + " cm",
                    textPos(calibration.p1, calibration.p2),
                    cv::FONT_HERSHEY_DUPLEX, fontScale,
                    cv::Scalar(200, 50, 0), textThickness, cv::LINE_AA);
    }

    // ===== Линии =====
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        const auto &line = lines[i];
        double lenCm = lineLengthCm(line);   // <-- каждый раз из калибровки
        bool selected = (i == selectedobject);
        cv::Scalar color = selected ? cv::Scalar(255, 255, 255) : cv::Scalar(0, 200, 0);

        cv::line(img, line.p1, line.p2, color, lineThickness, cv::LINE_AA);
        cv::putText(img, format(lenCm) + " cm",
                    textPos(line.p1, line.p2),
                    cv::FONT_HERSHEY_DUPLEX, fontScale, color, textThickness, cv::LINE_AA);
    }

    // ===== Полигоны =====
    const int polygonOffset = static_cast<int>(lines.size());
    for (int i = 0; i < static_cast<int>(polygons.size()); ++i) {
        const auto &poly = polygons[i];
        if (poly.points.size() < 3) continue;

        double areaCm2 = polygonAreaCm2(poly);   // <-- каждый раз из калибровки
        bool selected = ((polygonOffset + i) == selectedobject);
        cv::Scalar fillColor    = selected ? cv::Scalar(255, 255, 255) : cv::Scalar(255, 240, 200);
        cv::Scalar outlineColor = selected ? cv::Scalar(255, 255, 255) : cv::Scalar(255, 100, 0);
        cv::Scalar textColor    = selected ? cv::Scalar(255, 255, 255) : cv::Scalar(150, 50, 0);

        const cv::Point *ptsArr[] = { poly.points.data() };
        int npts[] = { static_cast<int>(poly.points.size()) };

        cv::Mat overlay = img.clone();
        cv::fillPoly(overlay, ptsArr, npts, 1, fillColor);
        cv::addWeighted(overlay, 0.20, img, 0.80, 0.0, img);

        cv::polylines(img, ptsArr, npts, 1, true, outlineColor, polyThickness, cv::LINE_AA);

        cv::Point center(0, 0);
        for (const auto &p : poly.points) center += p;
        center /= static_cast<int>(poly.points.size());

        cv::putText(img, format(areaCm2) + " cm2", center,
                    cv::FONT_HERSHEY_DUPLEX, fontScale, textColor, textThickness, cv::LINE_AA);
    }
}

std::vector<QString> Session::getObjects() const {
    std::vector<QString> objects;
    for (int i = 0; i < static_cast<int>(lines.size()); ++i)
        objects.push_back(QString("Line %1: %2 cm")
                              .arg(i)
                              .arg(lineLengthCm(lines[i]), 0, 'f', 2));
    for (int i = 0; i < static_cast<int>(polygons.size()); ++i)
        objects.push_back(QString("Polygon %1: %2 cm²")
                              .arg(i)
                              .arg(polygonAreaCm2(polygons[i]), 0, 'f', 2));
    return objects;
}

void Session::delAllObjects(){
    lines.clear();
    polygons.clear();
    renderImage();
}

void Session::selectedObject(int ind){
    selectedobject = ind;
}

cv::Mat Session::getMat() const {
    return img;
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

void Session::addLine(QPointF p1q, QPointF p2q) {   // без rl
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
