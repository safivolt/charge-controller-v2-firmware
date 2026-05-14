.. Safivolt:ChargeController:: v2-Firmware
   :name: Charge Controller v2

Overview
********

Application to control charging sessions for the safivolt e-bike charger

Building and Running
********************

This application can be built and executed on  stm32f429zi  as follows:

.. zephyr-app-commands::
   :zephyr-app: charge-controller-v2-firmware
   :host-os: unix
   :board: stm32f429zi
   :goals: run
   :compact:

Use -DOPENSAE_J1939_TARGET_PLATFORM=INTERNAL_CALLBACK for OpenSAE