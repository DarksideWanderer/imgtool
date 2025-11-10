// Simple OpenCV viewer for .ppm files
#include <opencv2/opencv.hpp>
#include <iostream>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: viewer <file.ppm>\n";
        return 1;
    }
    std::string path = argv[1];
    cv::Mat img = cv::imread(path, cv::IMREAD_UNCHANGED);
    if (img.empty()) {
        std::cerr << "Failed to open image: " << path << "\n";
        return 2;
    }
    const std::string win = "viewer - " + path;
    cv::namedWindow(win, cv::WINDOW_AUTOSIZE);
    cv::imshow(win, img);
    // Wait until user presses a key or closes the window
    cv::waitKey(0);
    return 0;
}
