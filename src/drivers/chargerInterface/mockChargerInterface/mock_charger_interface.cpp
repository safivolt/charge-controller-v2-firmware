#include <mock_charger_interface.h>


MockChargerInterface::MockChargerInterface(){

}

unsigned int MockChargerInterface::open(){

    return CHARGER_OK;
}

unsigned int MockChargerInterface::start(){

    return CHARGER_OK;
}

unsigned int MockChargerInterface::stop(){

    return CHARGER_OK;
}

unsigned int MockChargerInterface::close(){

    return CHARGER_OK;
}

MockChargerInterface::~MockChargerInterface(){

}

MockChargerInterface* MockChargerInterface::get_instance(){

    static MockChargerInterface _mock_charger_interface;
    return &_mock_charger_interface;
}