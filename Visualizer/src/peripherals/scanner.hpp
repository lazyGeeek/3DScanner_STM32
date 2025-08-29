#pragma once
#ifndef VISUALIZER_PERIPHERALS_SCANNER_HPP_
#define VISUALIZER_PERIPHERALS_SCANNER_HPP_

#include <filesystem>
#include <map>
#include <string>
#include <thread>

#include <imgui/imgui.h>

#include <windows.h>

#include "core/eventing/event.hpp"
#include "core/services/service_interface.hpp"

namespace Visualizer::Peripherals
{
    struct ScannerData
    {
        uint32_t Distance;
        int16_t AccelX;
        int16_t AccelY;
        int16_t AccelZ;

        int16_t GyroX;
        int16_t GyroY;
        int16_t GyroZ;

        int16_t MagnetX;
        int16_t MagnetY;
        int16_t MagnetZ;

        float Temperature;
        uint32_t TimeDelta;
    };

    struct CalibrationData
    {
        int16_t XMin;
        int16_t XMax;
        
        int16_t YMin;
        int16_t YMax;

        int16_t ZMin;
        int16_t ZMax;

        double XOffset;
        double YOffset;
        double ZOffset;
    };

    struct Extremes
    {
        float AccelXMin;
        float AccelXMax;

        float AccelYMin;
        float AccelYMax;

        float AccelZMin;
        float AccelZMax;
    };

    struct Kalman
    {
        double QAngle;
        double QBias;
        double RMeasure;
        double Angle;
        double Bias;
        double P[ 2 ][ 2 ];
    };

    struct Rotation
    {
        double Roll;
        double Pitch;
        double Yaw;
    };

    class Scanner : public Core::Services::IService
    {
    public:
        Scanner( const std::filesystem::path& projectPath );
        virtual ~Scanner() override;

        Scanner( const Scanner& other )             = delete;
        Scanner( Scanner&& other )                  = delete;
        Scanner& operator=( const Scanner& other )  = delete;
        Scanner& operator=( const Scanner&& other ) = delete;

        void draw( float dt );

        Core::Eventing::Event< Rotation > newDataEvent;

    private:
        void updateComPortsList();
        void connectToCurrentPort();
        void disconnectFromCurrentPort();
        void readData();
        void parseData( ScannerData& data );
        double GetKalmanFilter( Kalman& kalmna, double newAngle, double newRate, double dt );

        std::string getError();

        const double RAD_TO_DEG = 57.295779513082320876798154814105;
        const double ACCEL_SENSITIVITY = 16384.0;
        const double GYRO_SENSITIVITY = 131.0;
        const double MAGNET_SENSITIVITY = 1090.0;

        const uint32_t MAX_PORTS = 255;
        const size_t BUFFER_SIZE = 500;
        const ImVec4 m_redColor = ImVec4( 1.0f, 0.0f, 0.0f, 1.0f );
        const ImVec4 m_greenColor = ImVec4( 0.0f, 1.0f, 0.0f, 1.0f );

        CalibrationData m_magnetCalibData;
        Kalman m_kalmanRoll;
        Kalman m_kalmanPitch;
        Kalman m_kalmanYaw;

        Rotation m_previousRotation;

        std::map< std::string, std::string > m_comPortsList;
        std::string m_currentPort = "";

        std::filesystem::path m_magnetCalibFile = "";

        HANDLE m_portHandle = nullptr;

        bool m_isConnected = false;
        bool m_isCalibrating = false;
        bool m_isRestricted = true;
        bool m_isFiltered = false;
        bool m_isKalman = false;

        bool m_useCalibration = false;

        bool m_isRollEnabled = true;
        bool m_isPitchEnabled = true;
        bool m_isYawEnabled = true;

        std::thread m_readDataThread;

        ScannerData m_currentData = { 0 };

        Extremes m_accelExtremes;
    };
}

#endif // VISUALIZER_PERIPHERALS_SCANNER_HPP_
