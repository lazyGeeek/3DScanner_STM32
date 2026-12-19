#include "visualizer/calibration/mag_calibrator.hpp"

#include <algorithm>
#include <cmath>

namespace Visualizer::Calibration
{
    namespace
    {
        // One bin per direction of a 3x3x3 cube around the centre, except the
        // centre itself: 6 faces, 12 edges, 8 corners.
        std::optional<std::size_t> binIndex(const std::array<float, 3>& direction)
        {
            const float length = std::hypot(direction[0], direction[1], direction[2]);
            if (!(length > 0.0f))
                return std::nullopt;

            std::size_t index = 0;
            for (const float component : direction) {
                const float unit = component / length;
                // -1, 0 or +1 per axis: beyond ~22.5 degrees off the plane.
                const int cell = unit > 0.38f ? 2 : (unit < -0.38f ? 0 : 1);
                index = index * 3 + static_cast<std::size_t>(cell);
            }
            if (index == 13) // (0, 0, 0)
                return std::nullopt;
            return index > 13 ? index - 1 : index;
        }
    } // namespace

    void MagCalibrator::Reset()
    {
        *this = MagCalibrator {};
    }

    void MagCalibrator::AddSample(const std::array<std::int16_t, 3>& raw)
    {
        // The HMC5883L marks an overflowed axis with -4096.
        if (std::ranges::any_of(raw, [](std::int16_t value) {
                return value == SCANNER_HMC5883L_OVERFLOW;
            }))
            return;

        const std::array<float, 3> sample { static_cast<float>(raw[0]),
                                            static_cast<float>(raw[1]),
                                            static_cast<float>(raw[2]) };

        bool extended = false;
        for (std::size_t i = 0; i < 3; ++i) {
            if (m_samples == 0 || sample.at(i) < m_min.at(i)) {
                m_min.at(i) = sample.at(i);
                extended = true;
            }
            if (m_samples == 0 || sample.at(i) > m_max.at(i)) {
                m_max.at(i) = sample.at(i);
                extended = true;
            }
        }
        ++m_samples;

        // Keep every reading until full, then every 8th.
        if (m_keptCount < MaxKept && (m_samples < MaxKept || m_samples % 8 == 0))
            m_kept.at(m_keptCount++) = sample;

        if (extended)
            rebin(); // the centre moved
        else
            bin(sample);
    }

    void MagCalibrator::bin(const std::array<float, 3>& sample)
    {
        const std::array<float, 3> direction { sample[0] - m_binCentre[0],
                                               sample[1] - m_binCentre[1],
                                               sample[2] - m_binCentre[2] };
        if (const auto index = binIndex(direction))
            m_bins.at(*index) = true;
    }

    void MagCalibrator::rebin()
    {
        for (std::size_t i = 0; i < 3; ++i)
            m_binCentre.at(i) = (m_min.at(i) + m_max.at(i)) * 0.5f;

        m_bins.fill(false);
        for (std::size_t i = 0; i < m_keptCount; ++i)
            bin(m_kept.at(i));
    }

    std::size_t MagCalibrator::GetSampleCount() const
    {
        return m_samples;
    }

    std::array<float, 3> MagCalibrator::GetMinimum() const
    {
        return m_min;
    }

    std::array<float, 3> MagCalibrator::GetMaximum() const
    {
        return m_max;
    }

    float MagCalibrator::GetCoverage() const
    {
        const auto filled = std::ranges::count(m_bins, true);
        return static_cast<float>(filled) / static_cast<float>(DirectionBins);
    }

    std::optional<scanner_mag_correction> MagCalibrator::Compute() const
    {
        if (m_samples < 2)
            return std::nullopt;

        scanner_mag_correction correction {};
        if (!scanner_mag_correction_from_extents(m_min.data(), m_max.data(), &correction))
            return std::nullopt;
        return correction;
    }
} // namespace Visualizer::Calibration
