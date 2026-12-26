#ifndef _CHARGE_CONTROLLER_MOCK_CHARGER_INTERFACE_H
#define _CHARGE_CONTROLLER_MOCK_CHARGER_INTERFACE_H

#include <charger_interface.h>

class MockChargerInterface : public ChargerInterface {

    private:
        /**
         * @brief Default constructor
         */
        MockChargerInterface();

    public:
        /* 
         * @return unsigned int operation error code
         */
        unsigned int open() override;

        /**
         * @brief Start charging operation
         * 
         * @return unsigned int operation error code
         */
        unsigned int start() override;

        /**
         * @brief Stop charging operation
         * 
         * @return unsigned int operation error code
         */
        unsigned int stop() override;

        /**
         * @brief close connection to charger interface
         * 
         * @return unsigned int operation error code
         */
        unsigned int close() override;

        /**
         * @brief Destroy the Mock Charger Interface object
         * 
         */
        ~MockChargerInterface();

        /**
         * @brief Get the instance object
         * 
         * @return MockChargerInterface* default instance of MockChargerInterface
         */
        static MockChargerInterface* get_instance();

};



#endif //_CHARGE_CONTROLLER_MOCK_CHARGER_INTERFACE_H