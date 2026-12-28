#include <zephyr/logging/log.h>

#include <meter_controller.h>
#include <mock_meter_interface.h>
#include <em118091.h>

#include <event_dispatcher.h>

LOG_MODULE_REGISTER(cc_meter_controller, LOG_LEVEL_DBG);

static const char* meter_controller_state_parser(unsigned int state){

    switch(state){
        case meter_controller_states::METER_CONTROLLER_IDLE:
            return "METER_CONTROLLER_IDLE";
        case meter_controller_states::METER_CONTROLLER_ACTIVE:
            return "METER_CONTROLLER_ACTIVE";
        case meter_controller_states::METER_CONTROLLER_DONE:
            return "METER_CONTROLLER_DONE";
        case meter_controller_states::METER_CONTROLLER_ERROR:
            return "METER_CONTROLLER_ERROR";
        default:
            return "UNKNOWN_STATE";
    };

    return "UNKNOWN";
}

MeterController::MeterController(): FStateMachine(meter_controller_states::METER_CONTROLLER_MAX_STATES,
                                                    meter_controller_states::METER_CONTROLLER_IDLE,
                                                    "METER_CONTROLLER_FSM",
                                                    meter_controller_state_parser)
{

}

fsm_error_t MeterController::init(){

    fsm_error_t err = FStateMachine::init();

    //_meter_interface = MockMeterInterface::get_instance();
    _meter_interface = EM118091Meter::get_instance();

    if(_meter_interface == nullptr){
        return FSM_ERROR;
    }

    return err;
}

fsm_error_t MeterController::run(){

    return FStateMachine::run();
}

STATE_DEFINE(MeterController, Idle, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:

        case FSM_RUN_SIGNAL:

            if(_meter_interface->open() == METER_OK){
                FSM_TRANS(meter_controller_states::METER_CONTROLLER_ACTIVE);
                return;
            }else{
                FSM_TRANS(meter_controller_states::METER_CONTROLLER_ERROR);
                return;
            }

            break;
    };
}

STATE_DEFINE(MeterController, Active, FSMEvent){
    meter_telemetry_t _meter_telemetry;

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            if(_meter_interface->get_telemetry(_meter_telemetry) == METER_OK){
                FSMEventDispatcher::get_instance()->dispatch(std::make_shared<MeterTelemetryEvent>(std::move(_meter_telemetry)));
            }else{
                FSM_TRANS(meter_controller_states::METER_CONTROLLER_ERROR);
                return;
            }
            break;
    };
}

STATE_DEFINE(MeterController, Done, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            FSM_TRANS(meter_controller_states::METER_CONTROLLER_IDLE);
            break;
    };
}

STATE_DEFINE(MeterController, Error, FSMEvent){

    switch(ev->sig){
        case FSM_ENTRY_SIGNAL:
            FSMEventDispatcher::get_instance()->dispatch(std::make_shared<FSMEvent>(cc_fsm_signals::FSM_SIGNAL_METER_CONTROLLER_ERROR));
            break;
        
        case FSM_EXIT_SIGNAL:
            break;

        case FSM_RUN_SIGNAL:
            FSM_TRANS(meter_controller_states::METER_CONTROLLER_IDLE);
            break;
    };
}

MeterController* MeterController::get_instance(){

    static MeterController meter_controller;
    return &meter_controller;
}

MeterController::~MeterController(){

}