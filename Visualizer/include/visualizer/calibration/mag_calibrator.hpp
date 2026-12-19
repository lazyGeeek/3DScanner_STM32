#pragma once

#include <scanner/sensors.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace Visualizer::Calibration
{
    // Hard- and soft-iron calibration of the HMC5883L from raw readings taken
    // while the device is turned in every direction: the extremes of each
    // axis give the offset and the per-axis scale
    // (scanner_mag_correction_from_extents).
    //
    // Coverage tells how much of the sphere of directions was seen: the
    // result is only trustworthy near 100 %.
    class MagCalibrator
    {
    public:
        void Reset();

        // A raw reading (HMC5883L counts, X Y Z).
        void AddSample(const std::array<std::int16_t, 3>& raw);

        [[nodiscard]] std::size_t GetSampleCount() const;
        [[nodiscard]] std::array<float, 3> GetMinimum() const;
        [[nodiscard]] std::array<float, 3> GetMaximum() const;

        // Share (0..1) of the 26 direction bins around the current centre
        // that readings fell into.
        [[nodiscard]] float GetCoverage() const;

        // The correction, once every axis has a range.
        [[nodiscard]] std::optional<scanner_mag_correction> Compute() const;

        static constexpr std::size_t DirectionBins = 26;

    private:
        void rebin();
        void bin(const std::array<float, 3>& sample);

        // Readings kept to re-bin when the centre moves (decimated).
        static constexpr std::size_t MaxKept = 2048;
        std::array<std::array<float, 3>, MaxKept> m_kept {};
        std::size_t m_keptCount = 0;

        std::size_t m_samples = 0;
        std::array<float, 3> m_min {};
        std::array<float, 3> m_max {};
        std::array<bool, DirectionBins> m_bins {};
        std::array<float, 3> m_binCentre {};
    };
} // namespace Visualizer::Calibration
