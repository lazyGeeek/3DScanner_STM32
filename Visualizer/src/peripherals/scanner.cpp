#include "peripherals/scanner.hpp"

#include <fstream>
#include <iostream>
#include <thread>

#include <nlohmann/json.hpp>

#include <glm\glm.hpp>

namespace Visualizer::Peripherals
{
    Scanner::Scanner( const std::filesystem::path& projectPath )
    {
        m_magnetCalibFile = projectPath / "Config" / "MagnetCalib.json";
        
        SecureZeroMemory( &m_currentData, sizeof( ScannerData ) );
        SecureZeroMemory( &m_previousRotation, sizeof( Rotation ) );
        SecureZeroMemory( &m_magnetCalibData, sizeof( CalibrationData ) );

        m_isFiltered = true;

        m_kalmanPitch.QAngle = 0.001f;
        m_kalmanPitch.QBias = 0.003f;
        m_kalmanPitch.RMeasure = 0.03f;

        m_kalmanRoll.QAngle = 0.001f;
        m_kalmanRoll.QBias = 0.003f;
        m_kalmanRoll.RMeasure = 0.03f;

        m_kalmanYaw.QAngle = 0.001f;
        m_kalmanYaw.QBias = 0.003f;
        m_kalmanYaw.RMeasure = 0.03f;

        m_accelExtremes.AccelXMin = 100.0f;
        m_accelExtremes.AccelXMax = -100.0f;

        m_accelExtremes.AccelYMin = 100.0f;
        m_accelExtremes.AccelYMax = -100.0f;

        m_accelExtremes.AccelZMin = 100.0f;
        m_accelExtremes.AccelZMax = -100.0f;

        try
        {
            if ( std::filesystem::exists( m_magnetCalibFile ) )
            {
                std::ifstream input( m_magnetCalibFile );
                auto calibDataJson = nlohmann::json();
                input >> calibDataJson;
                
                if ( calibDataJson.contains( "X" ) &&
                     calibDataJson[ "X" ].contains( "Min" ) )
                {
                    m_magnetCalibData.XMin = calibDataJson.at( "X" ).at( "Min" );
                }

                if ( calibDataJson.contains( "X" ) &&
                     calibDataJson[ "X" ].contains( "Max" ) )
                {
                    m_magnetCalibData.XMax = calibDataJson.at( "X" ).at( "Max" );
                }

                if ( calibDataJson.contains( "Y" ) &&
                     calibDataJson[ "Y" ].contains( "Min" ) )
                {
                    m_magnetCalibData.YMin = calibDataJson.at( "Y" ).at( "Min" );
                }

                if ( calibDataJson.contains( "Y" ) &&
                     calibDataJson[ "Y" ].contains( "Max" ) )
                {
                    m_magnetCalibData.YMax = calibDataJson.at( "Y" ).at( "Max" );
                }

                if ( calibDataJson.contains( "Z" ) &&
                     calibDataJson[ "Z" ].contains( "Min" ) )
                {
                    m_magnetCalibData.ZMin = calibDataJson.at( "Z" ).at( "Min" );
                }

                if ( calibDataJson.contains( "Z" ) &&
                     calibDataJson[ "Z" ].contains( "Max" ) )
                {
                    m_magnetCalibData.ZMax = calibDataJson.at( "Z" ).at( "Max" );
                }

                m_magnetCalibData.XOffset = ( m_magnetCalibData.XMin + m_magnetCalibData.XMax ) / 2.0;
                m_magnetCalibData.YOffset = ( m_magnetCalibData.YMin + m_magnetCalibData.YMax ) / 2.0;
                m_magnetCalibData.ZOffset = ( m_magnetCalibData.ZMin + m_magnetCalibData.ZMax ) / 2.0;
            }
        }
        catch( std::exception& ex )
        {
            std::cerr << "Failed to read calibration data: " << ex.what() << std::endl;
        }

        updateComPortsList();
    }

    Scanner::~Scanner()
    {
        disconnectFromCurrentPort();
    }

    void Scanner::draw( float dt )
    {
        int windowFlags = ImGuiWindowFlags_HorizontalScrollbar;

        if ( ImGui::Begin( "Scanner", nullptr, windowFlags ) )
        {
            if ( ImGui::BeginCombo( "Com Ports", m_currentPort.c_str() ) )
            {
                for ( const auto& port : m_comPortsList )
                {
                    const bool is_selected = ( port.first == m_currentPort );
                    if ( ImGui::Selectable( port.first.c_str(), is_selected ) )
                        m_currentPort = port.first;

                    if ( is_selected )
                        ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }

            if ( ImGui::Button( "Refresh" ) )
                updateComPortsList();

                
            if ( m_currentPort != "" && !m_isConnected )
            {
                ImGui::SameLine();

                if ( ImGui::Button( "Connect" ) )
                    connectToCurrentPort();
            }

            if ( m_isConnected )
            {
                ImGui::SameLine();

                if ( ImGui::Button( "Disconnect" ) )
                    disconnectFromCurrentPort();
            }

            ImGui::Separator();

            if ( m_isConnected )
            {
                ImGui::TextColored( m_greenColor, "Status: Connected" );
                ImGui::NewLine();
                
                ImGui::Checkbox( "Is Restricted", &m_isRestricted );
                ImGui::Checkbox( "Is Filtered", &m_isFiltered );
                ImGui::SameLine();
                ImGui::Checkbox( "Is Kalman Filter", &m_isKalman );
                ImGui::NewLine();

                ImGui::Text("Scanner's Data:");
                ImGui::Text( "Distance: %d cm", m_currentData.Distance );
                ImGui::Text( "Accelerometer X: %d g; Y: %d g; Z: %d g", m_currentData.AccelX, m_currentData.AccelY, m_currentData.AccelZ );
                ImGui::Text( "Gyroscope X: %d °/s; Y: %d °/s; Z: %d °/s", m_currentData.GyroX,  m_currentData.GyroY, m_currentData.GyroZ );
                ImGui::Text( "Magnetometer X: %d Ga; Y: %d Ga; Z: %d Ga", m_currentData.MagnetX,  m_currentData.MagnetY, m_currentData.MagnetZ );
                ImGui::Text( "Temperature: %d °C", static_cast< int >( m_currentData.Temperature ) );

                ImGui::NewLine();
                ImGui::Checkbox( "Roll", &m_isRollEnabled );
                ImGui::SameLine();
                ImGui::Checkbox( "Pitch", &m_isPitchEnabled );
                ImGui::SameLine();
                ImGui::Checkbox( "Yaw", &m_isYawEnabled );

                ImGui::Text( "Roll: %g; Pitch: %g; Yaw: %g", m_previousRotation.Roll, m_previousRotation.Pitch, m_previousRotation.Yaw );
                ImGui::Text( "Time Delta: %d ms", m_currentData.TimeDelta );

                ImGui::NewLine();
                ImGui::Separator();
                ImGui::NewLine();

                ImGui::Checkbox( "Calibrate Magnetometr", &m_useCalibration );

                if ( !m_isCalibrating && ImGui::Button( "Calibrate" ) )
                {
                    SecureZeroMemory( &m_magnetCalibData, sizeof( CalibrationData ) );
                    m_isCalibrating = true;
                }

                ImGui::NewLine();
                
                if ( m_isCalibrating && ImGui::Button( "Stop Calibration" ) )
                {
                    m_isCalibrating = false;
                    
                    try
                    {
                        auto outputJson = nlohmann::json();
                        outputJson[ "X" ][ "Min" ] = m_magnetCalibData.XMin;
                        outputJson[ "X" ][ "Max" ] = m_magnetCalibData.XMax;
                        outputJson[ "Y" ][ "Min" ] = m_magnetCalibData.YMin;
                        outputJson[ "Y" ][ "Max" ] = m_magnetCalibData.YMax;
                        outputJson[ "Z" ][ "Min" ] = m_magnetCalibData.ZMin;
                        outputJson[ "Z" ][ "Max" ] = m_magnetCalibData.ZMax;

                        std::ofstream output( m_magnetCalibFile );
                        output << outputJson.dump();
                    }
                    catch( std::exception& ex )
                    {
                        std::cerr << "Failed to created calibration data: " << ex.what() << std::endl;
                    }
                }

                ImGui::Text( "Calibration Data:" );
                ImGui::Text( "Min X: %d Ga; Max X: %d Ga;", m_magnetCalibData.XMin, m_magnetCalibData.XMax );
                ImGui::Text( "Min Y: %d Ga; Max Y: %d Ga;", m_magnetCalibData.YMin, m_magnetCalibData.YMax );
                ImGui::Text( "Min Z: %d Ga; Max Z: %d Ga;", m_magnetCalibData.ZMin, m_magnetCalibData.ZMax );

                ImGui::NewLine();
                ImGui::Text( "Offset X: %g; Y: %g; Z: %g;", m_magnetCalibData.XOffset, m_magnetCalibData.YOffset, m_magnetCalibData.ZOffset );
            }
            else
                ImGui::TextColored( m_redColor, "Status: Disconnected" );

            ImGui::End();
        }
    }

    void Scanner::updateComPortsList()
    {
        disconnectFromCurrentPort();

        m_comPortsList.clear();
        m_currentPort = "";
        
        const uint32_t CHAR_NUM = 1024;
        char path[ CHAR_NUM ] = "\0";
        SecureZeroMemory( path, CHAR_NUM );
        
        for ( uint32_t i = 0; i < MAX_PORTS; ++i )
        {
            std::string name = "COM" + std::to_string( i );
            DWORD device = QueryDosDeviceA( name.c_str(), path, CHAR_NUM - 1 );

            if ( device == 0 ) continue;
            
            m_comPortsList.emplace( name, path );
        }

        if ( m_comPortsList.size() > 0 )
            m_currentPort = (*m_comPortsList.begin()).first;
    }

    void Scanner::connectToCurrentPort()
    {
        if ( m_currentPort == "" )
            return;

        if ( m_portHandle )
            CloseHandle( m_portHandle );

        m_portHandle = CreateFile( m_currentPort.c_str(), GENERIC_READ | GENERIC_WRITE,
            0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0 );

        if ( m_portHandle == INVALID_HANDLE_VALUE )
        {
            if ( GetLastError() == ERROR_FILE_NOT_FOUND )
            {
                std::cout << "Error: File not found" << std::endl;
                disconnectFromCurrentPort();
                return;
            }

            std::cout << "Error: " << getError() << std::endl;
            disconnectFromCurrentPort();
            return;
        }

        DCB dcb = { 0 };
        SecureZeroMemory( &dcb, sizeof( DCB ) );
        dcb.DCBlength = sizeof( DCB );

        if ( !GetCommState( m_portHandle, &dcb ) )
        {
            std::cout << "Error: " << getError() << std::endl;
            disconnectFromCurrentPort();
            return;
        }

        dcb.BaudRate = CBR_9600;
        dcb.ByteSize = 8;
        dcb.StopBits = ONESTOPBIT;
        dcb.Parity = NOPARITY;

        if ( !SetCommState( m_portHandle, &dcb ) )
        {
            std::cout << "Error: " << getError() << std::endl;
            disconnectFromCurrentPort();
            return;
        }

        m_isConnected = true;

        m_readDataThread = std::thread( &Scanner::readData, this );
    }

    void Scanner::disconnectFromCurrentPort()
    {
        m_isConnected = false;
        
        if ( m_readDataThread.joinable() )
            m_readDataThread.join();

        if ( m_portHandle )
            CloseHandle( m_portHandle );

        m_portHandle = nullptr;
    }

    void Scanner::readData()
    {
        if ( !m_portHandle )
            return;
            
        uint8_t value = 0;

        std::string stream = "";

        while ( m_isConnected )
        {
            if ( !ReadFile( m_portHandle, &value, 1, NULL, NULL ) )
            {
                std::cout << "Error reading data: " << getError() << std::endl;
                continue;
            }

            if ( value != '\0' )
                stream += value;
            

            if ( stream != "" && value == '\0' )
            {
                try
                {
                    auto json = nlohmann::json::parse( stream );
                    
                    stream = "";

                    if ( !json.empty() && json.contains( "Error" ) )
                    {
                        std::cout << "Device Error: " << json.at( "Error" ) << std::endl;
                        break;
                    }

                    if ( json.empty() )
                    {
                        std::cout << "Error: No data" << std::endl;
                        continue;
                    }

                    if ( !json.contains( "Distance" ) )
                    {
                        std::cout << "Error: No distance data" << std::endl;
                        continue;
                    }
                    
                    uint32_t distance = json.at( "Distance" );

                    if ( distance > 0 )
                    {
                        ScannerData newData;
                        newData.Distance = distance;

                        if ( !json.contains( "Accel" ) )
                        {
                            std::cout << "Error: No accelerator data" << std::endl;
                            continue;
                        }

                        auto accel = json.at( "Accel" );

                        if ( accel.empty() || !accel.contains( "X" ) || 
                             !accel.contains( "Y" ) || !accel.contains( "Z" ) )
                        {
                            std::cout << "Error: No accelerator data" << std::endl;
                            continue;
                        }

                        newData.AccelX = accel.at( "X" );
                        newData.AccelY = accel.at( "Y" );
                        newData.AccelZ = accel.at( "Z" );

                        if ( !json.contains( "Gyro" ) )
                        {
                            std::cout << "Error: No gyroscope data" << std::endl;
                            continue;
                        }

                        auto gyro = json.at( "Gyro" );

                        if ( gyro.empty() || !gyro.contains( "X" ) || 
                             !gyro.contains( "Y" ) || !gyro.contains( "Z" ) )
                        {
                            std::cout << "Error: No gyroscope data" << std::endl;
                            continue;
                        }

                        newData.GyroX = gyro.at( "X" );
                        newData.GyroY = gyro.at( "Y" );
                        newData.GyroZ = gyro.at( "Z" );

                        if ( !json.contains( "Magnet" ) )
                        {
                            std::cout << "Error: No magnetometr data" << std::endl;
                            continue;
                        }

                        auto magnet = json.at( "Magnet" );

                        if ( magnet.empty() || !magnet.contains( "X" ) || 
                             !magnet.contains( "Y" ) || !magnet.contains( "Z" ) )
                        {
                            std::cout << "Error: No magnetometer data" << std::endl;
                            continue;
                        }

                        newData.MagnetX = magnet.at( "X" );
                        newData.MagnetY = magnet.at( "Y" );
                        newData.MagnetZ = magnet.at( "Z" );

                        if ( !json.contains( "Temperature" ) )
                        {
                            std::cout << "Error: No temperature data" << std::endl;
                            continue;
                        }

                        newData.Temperature = json.at( "Temperature" );

                        if ( json.contains( "TimeDelta" ) )
                            newData.TimeDelta = json.at( "TimeDelta" );
                        else
                            newData.TimeDelta = 0;

                        m_currentData = newData;

                        if ( m_isCalibrating )
                        {
                            if ( newData.MagnetX > m_magnetCalibData.XMax )
                                m_magnetCalibData.XMax = newData.MagnetX;
                            
                            if ( newData.MagnetX < m_magnetCalibData.XMin )
                                m_magnetCalibData.XMin = newData.MagnetX;

                            m_magnetCalibData.XOffset = ( m_magnetCalibData.XMin + m_magnetCalibData.XMax ) / 2.0;
                            
                            if ( newData.MagnetY > m_magnetCalibData.YMax )
                                m_magnetCalibData.YMax = newData.MagnetY;
                            
                            if ( newData.MagnetY < m_magnetCalibData.YMin )
                                m_magnetCalibData.YMin = newData.MagnetY;

                            m_magnetCalibData.YOffset = ( m_magnetCalibData.YMin + m_magnetCalibData.YMax ) / 2.0;
                            
                            if ( newData.MagnetZ > m_magnetCalibData.ZMax )
                                m_magnetCalibData.ZMax = newData.MagnetZ;
                            
                            if ( newData.MagnetZ < m_magnetCalibData.ZMin )
                                m_magnetCalibData.ZMin = newData.MagnetZ;
                            
                            m_magnetCalibData.ZOffset = ( m_magnetCalibData.ZMin + m_magnetCalibData.ZMax ) / 2.0;
                        }
                        else
                            parseData( newData );
                    }
                }
                catch( std::exception& ex )
                {
                    stream = "";
                    std::cout << "Error: " << ex.what() << std::endl;
                    continue;
                }
            }
            else if ( stream.size() > BUFFER_SIZE )
            {
                stream = "";
                std::cout << "Error: To match data read. Releasing buffer." << std::endl;
                continue;
            }
        }
    }

    std::string Scanner::getError()
    {
        const uint32_t CHAR_NUM = 1024;
        char lastError[ CHAR_NUM ] = "\0";
        SecureZeroMemory( lastError, CHAR_NUM );

        FormatMessage( FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
            GetLastError(), MAKELANGID( LANG_NEUTRAL, SUBLANG_DEFAULT ),
            lastError, CHAR_NUM - 1, NULL );

        return lastError;
    }

    void Scanner::parseData( ScannerData& data )
    {
        Rotation out;

        double dt = data.TimeDelta / 1000.0;

        double accelX = data.AccelX / ACCEL_SENSITIVITY;
        double accelY = data.AccelY / ACCEL_SENSITIVITY;
        double accelZ = data.AccelZ / ACCEL_SENSITIVITY;

        double gyroX = data.GyroX / GYRO_SENSITIVITY;
        double gyroY = data.GyroY / GYRO_SENSITIVITY;
        double gyroZ = data.GyroZ / GYRO_SENSITIVITY;

        double roll = 0.0;
        double pitch = 0.0;

        double rollDeg = 0.0;
        double pitchDeg = 0.0;

        if ( m_isRestricted )
        {
            roll = atan2( accelY, accelZ );
            rollDeg = glm::degrees( roll );
            pitch = atan( -accelX / sqrt( accelY * accelY + accelZ * accelZ ) );
            pitchDeg = glm::degrees( pitch );

            // This fixes the transition problem when the yaw angle jumps between -180 and 180 degrees
            if ( rollDeg > 90.0 && m_previousRotation.Roll < -90.0 )
            {
                out.Roll = 180.0 + ( 180.0 + m_previousRotation.Roll );
                m_kalmanRoll.Angle = out.Roll;
            }
            else if ( rollDeg < -90.0 && m_previousRotation.Roll > 90.0 )
            {
                out.Roll = -180.0 + ( m_previousRotation.Roll - 180.0 );
                m_kalmanRoll.Angle = out.Roll;
            }
            else
            {
                if ( m_isFiltered )
                {
                    if ( m_isKalman )
                        out.Roll = GetKalmanFilter( m_kalmanRoll, rollDeg, gyroX, dt );
                    else
                        out.Roll = 0.98 * ( m_previousRotation.Roll + gyroX * dt ) + 0.02 * rollDeg;
                }
                else
                    out.Roll = rollDeg;
            }
        
            // Invert rate, so it fits the restricted accelerometer reading
            if ( abs( out.Roll ) > 90.0 )
            {
                gyroY = -gyroY;
            }

            if ( m_isFiltered )
            {
                if ( m_isKalman )
                    out.Pitch = GetKalmanFilter( m_kalmanPitch, pitchDeg, gyroY, dt);
                else
                    out.Pitch = 0.98 * ( m_previousRotation.Pitch + gyroY * dt ) + 0.02 * pitchDeg;
            }
            else
                out.Pitch = pitchDeg;
        }
        else
        {
            roll = atan( accelY / sqrt( accelX * accelX + accelZ * accelZ ) );
            rollDeg = glm::degrees( roll );
            pitch = atan2( -accelX, accelZ );
            pitchDeg = glm::degrees( pitch );

            // This fixes the transition problem when the yaw angle jumps between -180 and 180 degrees
            if ( pitchDeg > 90.0 && m_previousRotation.Pitch < -90.0 )
            {
                out.Pitch = 180.0 + ( 180.0 + m_previousRotation.Pitch );
                m_kalmanPitch.Angle = out.Pitch;
            }
            else if ( pitchDeg < -90.0 && m_previousRotation.Pitch > 90.0 )
            {
                out.Pitch = -180.0 + ( m_previousRotation.Pitch - 180.0 );
                m_kalmanPitch.Angle = out.Pitch;
            }
            else
            {
                if ( m_isFiltered )
                {
                    if ( m_isKalman )
                        out.Pitch = GetKalmanFilter( m_kalmanPitch, pitchDeg, gyroY, dt );
                    else
                        out.Pitch = 0.98 * ( m_previousRotation.Pitch + gyroY * dt ) + 0.02 * pitchDeg;
                }
                else
                    out.Pitch = pitchDeg;
            }
        
            // Invert rate, so it fits the restricted accelerometer reading
            if ( abs( out.Pitch ) > 90.0 )
                gyroX = -gyroX;

            if ( m_isFiltered )
            {
                if ( m_isKalman )
                    out.Roll = GetKalmanFilter( m_kalmanRoll, rollDeg, gyroX, dt );
                else
                    out.Roll = 0.98 * ( m_previousRotation.Roll + gyroX * dt ) + 0.02 * rollDeg;
            }
            else
                out.Roll = rollDeg;
        }
        
        double magnetX = 0.0;
        double magnetY = 0.0;
        double magnetZ = 0.0;

        if ( m_useCalibration )
        {
            magnetX = -( data.MagnetX + m_magnetCalibData.XOffset ) / MAGNET_SENSITIVITY;
            magnetY = ( data.MagnetY + m_magnetCalibData.YOffset ) / MAGNET_SENSITIVITY;
            magnetZ = -( data.MagnetZ + m_magnetCalibData.ZOffset ) / MAGNET_SENSITIVITY;
        }
        else
        {
            magnetX = -data.MagnetX / MAGNET_SENSITIVITY;
            magnetY = data.MagnetY / MAGNET_SENSITIVITY;
            magnetZ = -data.MagnetZ / MAGNET_SENSITIVITY;
        }

        double mx = 0.0;
        double my = 0.0;
        double yawDeg = 0.0;

        if ( m_isRestricted )
        {
            mx = magnetX * cos( glm::radians( out.Pitch ) ) + magnetZ * sin( glm::radians( out.Pitch ) );
            my = magnetX * sin( glm::radians( out.Pitch ) ) * sin( glm::radians( out.Roll ) ) + magnetY * cos( glm::radians( out.Roll ) ) - magnetZ * sin( glm::radians( out.Roll ) ) * cos( glm::radians( out.Pitch ) );
            yawDeg = glm::degrees( atan2( my, mx ) );
        }
        else
        {
            mx = magnetX * cos( glm::radians( out.Pitch ) ) + magnetY * sin( glm::radians( out.Pitch ) ) * sin( glm::radians( out.Roll ) ) + magnetZ * sin( glm::radians( out.Pitch ) ) * cos( glm::radians( out.Roll ) );
            my = magnetY * cos( glm::radians( out.Roll ) ) - magnetZ * sin( glm::radians( out.Roll ) );
            yawDeg = glm::degrees( -atan2( -my, mx ) );
        }

        // This fixes the transition problem when the yaw angle jumps between -180 and 180 degrees
        if ( yawDeg > 90.0 && m_previousRotation.Yaw < -90.0 )
        {
            out.Yaw = 180.0 + ( 180.0 + m_previousRotation.Yaw );
            m_kalmanYaw.Angle = out.Yaw;
        }
        else if ( yawDeg < -90.0 && m_previousRotation.Yaw > 90.0 )
        {
            out.Yaw = -180.0 + ( m_previousRotation.Yaw - 180.0 );
            m_kalmanYaw.Angle = out.Yaw;
        }
        else
        {
            if ( m_isFiltered )
            {
                if ( m_isKalman )
                    out.Yaw = GetKalmanFilter( m_kalmanYaw, yawDeg, gyroZ, dt );
                else
                    out.Yaw = 0.98 * ( m_previousRotation.Yaw + gyroZ * dt ) + 0.02 * yawDeg;
            }
            else
                out.Yaw = yawDeg;
        }

        m_previousRotation = out;

        if ( !m_isRollEnabled )
            out.Roll = 0.0;

        if ( !m_isPitchEnabled )
            out.Pitch = 0.0;

        if ( !m_isYawEnabled )
            out.Yaw = 0.0;

        newDataEvent.invoke( out );
    }

    double Scanner::GetKalmanFilter( Kalman& kalman, double newAngle, double newRate, double dt )
    {
        double rate = newRate - kalman.Bias;
        kalman.Angle += dt * rate;

        kalman.P[ 0 ][ 0 ] += dt * ( dt * kalman.P[ 1 ][ 1 ] - kalman.P[ 0 ][ 1 ] - kalman.P[ 1 ][ 0 ] + kalman.QAngle );
        kalman.P[ 0 ][ 1 ] -= dt * kalman.P[ 1 ][ 1 ];
        kalman.P[ 1 ][ 0 ] -= dt * kalman.P[ 1 ][ 1 ];
        kalman.P[ 1 ][ 1 ] += kalman.QBias * dt;

        double S = kalman.P[ 0 ][ 0 ] + kalman.RMeasure;
        double K[ 2 ];
        K[ 0 ] = kalman.P[ 0 ][ 0 ] / S;
        K[ 1 ] = kalman.P[ 1 ][ 0 ] / S;

        double y = newAngle - kalman.Angle;
        kalman.Angle += K[ 0 ] * y;
        kalman.Bias += K[ 1 ] * y;

        double P00_temp = kalman.P[ 0 ][ 0 ];
        double P01_temp = kalman.P[ 0 ][ 1 ];

        kalman.P[ 0 ][ 0 ] -= K[ 0 ] * P00_temp;
        kalman.P[ 0 ][ 1 ] -= K[ 0 ] * P01_temp;
        kalman.P[ 1 ][ 0 ] -= K[ 1 ] * P00_temp;
        kalman.P[ 1 ][ 1 ] -= K[ 1 ] * P01_temp;

        return kalman.Angle;
    }
}