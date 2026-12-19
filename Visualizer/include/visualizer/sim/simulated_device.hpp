#pragma once

#include <scanner/navigation.h>
#include <scanner/protocol.h>
#include <scanner/sensors.h>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <random>
#include <span>
#include <vector>

namespace Visualizer::Sim
{
    struct SimulationConfig
    {
        std::uint32_t Seed = 1;
        std::uint16_t SampleRateHz = 200; // IMU and fusion, like the firmware
        std::uint16_t StreamRateHz = 50;
        bool Compact = false;

        float StartStill = 2.0f; // s still at power-up (orientation settles)
        float MoveTime = 4.0f;   // s moving between stops
        float PauseTime = 1.5f;  // s still at each stop (zero-velocity updates)

        // The room the rangefinder sees, relative to the start position.
        glm::vec3 RoomMin { -2.5f, -2.0f, -1.2f };
        glm::vec3 RoomMax { 2.5f, 2.0f, 1.4f };

        // Sensor errors.
        glm::vec3 GyroBias { 0.010f, -0.008f, 0.005f };      // rad/s
        glm::vec3 MagHardIronCounts { 60.0f, -40.0f, 25.0f }; // HMC5883L counts
        // Start with the hard iron already corrected, as if the app had sent a
        // stored calibration (its motion is too flat to calibrate from).
        bool MagPreCalibrated = true;
        float AccelNoise = 0.03f;       // m/s^2
        float GyroNoise = 0.003f;       // rad/s
        float MagNoiseCounts = 2.0f;
        float PressureNoisePa = 2.0f;
        float DistanceNoise = 0.005f;   // m
    };

    // The true motion at an instant.
    struct TruePose
    {
        glm::vec3 Position { 0.0f };
        glm::quat Orientation { 1.0f, 0.0f, 0.0f, 0.0f };
        glm::vec3 Velocity { 0.0f };
        glm::vec3 Acceleration { 0.0f };       // world frame, without gravity
        glm::vec3 AngularVelocity { 0.0f };    // body frame, rad/s
    };

    // A GY-86 scanner in software. It moves along a loop with stops, samples
    // its sensors with noise, bias and quantization, runs the same navigation
    // filter as the firmware, and speaks the same protocol: it answers HELLO,
    // RESET_POSE, CALIBRATE_GYRO, SET_MAG_CAL and SET_STREAM.
    //
    // Deterministic for a given seed. Time advances only with Step().
    class SimulatedDevice
    {
    public:
        explicit SimulatedDevice(SimulationConfig config = {});

        // Advances one IMU sample.
        void Step();

        // Advances by whole samples until `seconds` have passed.
        void Advance(double seconds);

        // Bytes from the host: complete frames are handled as commands.
        void Receive(std::span<const std::uint8_t> bytes);

        // Frames produced since the last call.
        [[nodiscard]] std::vector<std::uint8_t> TakeOutput();

        [[nodiscard]] double GetTime() const;
        [[nodiscard]] TruePose GetTruePose() const;
        [[nodiscard]] const scanner_nav& GetNavigation() const;
        [[nodiscard]] const SimulationConfig& GetConfig() const;

        // Where a ray from `origin` along `direction` leaves the room, or a
        // negative value if it doesn't.
        [[nodiscard]] float CastRay(glm::vec3 origin, glm::vec3 direction) const;

    private:
        [[nodiscard]] TruePose truth(double motionTime) const;
        void handle(const scanner_message& message);
        void sampleSensors(const TruePose& pose);
        void emit(scanner_message& message);
        void emitState();
        void emitInfo();
        void emitAck(std::uint8_t command, std::uint8_t seq, scanner_ack_status status);
        [[nodiscard]] float noise(float sigma);

        SimulationConfig m_config;
        std::mt19937 m_random;
        std::normal_distribution<float> m_normal { 0.0f, 1.0f };

        scanner_nav m_nav {};
        scanner_decoder m_decoder {};
        scanner_mag_correction m_magCorrection {};
        bool m_magCalibrated = false;

        std::uint64_t m_samples = 0;
        double m_motionTime = 0.0; // stops while the gyro is calibrated
        std::uint8_t m_seq = 0;

        scanner_state m_state {};   // last sensor readings
        float m_distance = -1.0f;
        float m_pressure = 0.0f;

        std::vector<std::uint8_t> m_output;
    };
} // namespace Visualizer::Sim
