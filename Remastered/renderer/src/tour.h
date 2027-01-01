#pragma once
#include "render.h"
#include <functional>
std::vector<std::vector<float>> tour(const Scene& s, float height, float speed, const std::vector<V3>& stops); // keys of a flight along the streets from stop to stop
void measure(Renderer& r, const std::vector<std::vector<float>>& keys, const std::string& name, double fps, double secs, const std::function<void(float)>& update);
