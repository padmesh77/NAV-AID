NAV-AID – Intelligent Ambulance Traffic Signal Priority System

An AI-Assisted Emergency Vehicle Priority and Traffic Management System**

Project Overview

NAV-AID is an embedded system-based solution designed to reduce ambulance delays at traffic intersections by providing intelligent traffic signal priority.

The system uses ESP32-based wireless communication, authentication mechanisms and an AI-based decision-support model to detect approaching ambulances and manage traffic signal transitions safely.

Key Features

- Wireless communication using ESP-NOW.
- Ambulance authentication using a shared key.
- Ambulance distance, speed and movement trend monitoring.
- MissMinutes AI-based decision support.
- Automatic traffic signal priority.
- Real-time monitoring using ThingsBoard.
- Emergency status and junction monitoring.

Technologies Used

- ESP32
- Arduino IDE
- ESP-NOW
- Python
- TensorFlow / Keras
- TensorFlow Lite Micro
- ThingsBoard Community Edition

MissMinutes AI

MissMinutes is the AI decision-support model developed for NAV-AID.

Inputs:
- Ambulance distance
- Ambulance speed
- Movement trend

Outputs:
- WAIT
- PREPARE
- PRIORITY

The trained model is converted into TensorFlow Lite format and integrated into the ESP32-based junction system. Deterministic safety-control logic manages the actual traffic signal transitions.

Working Principle

1. The ambulance unit transmits emergency information to the junction controller.
2. The junction authenticates the ambulance request.
3. Distance, speed and movement trend are evaluated.
4. MissMinutes AI generates a decision.
5. The junction controller provides appropriate traffic signal priority.
6. ThingsBoard displays real-time system information.
7. Normal traffic operation resumes after the ambulance passes.

Achievement

Second Runner-Up – Zéphyr Hackathon

A national-level hackathon conducted by Puducherry Technological University in collaboration with Microsoft Innovators Hub.

Future Improvements

- GPS/GNSS-based ambulance tracking.
- Multiple ambulance handling.
- Real-time traffic density monitoring.
- Multi-junction coordination.
- Enhanced AI-based decision support.

Team

Developed by Electronics and Communication Engineering students of Puducherry Technological University.

NAV-AID – Every Second Matters.

License

This project is intended for educational, research and prototype development purposes.