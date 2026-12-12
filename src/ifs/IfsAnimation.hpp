#pragma once

#include "ifs/IfsRenderer.hpp"

#include <filesystem>

/// Generates, exports and previews one frame per application tick.
class IfsAnimation : public FractalRenderer {
public:
    const char* name() const override { return "IFS animation"; }
    bool drawControls() override;
    bool tick() override;
    void render(Image& image) override;
    void loadScenario(const std::string& path);
    void start(const std::filesystem::path& directory, bool bmp);

private:
    using Definition = std::vector<AffineTransform>;
    std::vector<Definition> shapes_{2};
    std::vector<int> durations_{100};
    std::vector<std::string> labels_{"", ""};
    int width_ = 800, height_ = 600, points_ = 100000;
    int format_ = 0;
    int selectedFile_ = 0;
    bool running_ = false, bmp_ = false;
    std::size_t segment_ = 0;
    int frame_ = 0;
    long long written_ = 0, total_ = 0;
    Definition from_, to_;
    IfsRenderer renderer_;
    Image preview_;
    std::filesystem::path output_;
    std::string message_;
};
