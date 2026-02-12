#ifndef _CHARGE_CONTROLLER_YSTECH_CHARGER
#define _CHARGE_CONTROLLER_YSTECH_CHARGER

#include <zephyr/kernel.h>

#include <charger_interface.h>
#include <can_driver.h>

/**
 * @brief Data received from the charger
 * 
 */
typedef struct charger_data {
    double voltage;
    double current;
    uint8_t status;
}charger_data_t;

class YstechCharger : public ChargerInterface {

    private:
      
        /**
         * @brief Interface to handle phy_communication
         * 
         */
        CanBus can_interface;

        /**
         * @brief Get the telemetry from the charger
         * 
         * @return charger_data_t charger data obtained
         */
        charger_data_t get_telemetry() const;

    protected:

        /**
         * @brief handles polling the charger every 500ms to keep it active
         * 
         */
        struct k_work_delayable charger_poll;

        /**
         * @brief Stores current charger data
         * 
         */
        charger_data_t charger_telemetry;


    public:

        /**
         * @brief Construct a new Ystech Charger object
         * 
         */
        YstechCharger(struct device* can_device);

        /**
         * @brief Open connection to a charger interface
         * 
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
         * @brief perform a configuration operation to a charger
         * 
         * @param data data to be used for configuration
         * @param cmd config type
         * @return unsigned int 
         */
        unsigned int ioctl(void* data, unsigned int cmd);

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
         * @brief handler to poll the charger at set interval;
         * 
         */
        static void poll_charger(struct k_work *work);

        /**
         * @brief callback to receive data from charger
         * 
         * @param dev 
         * @param frame 
         * @param user_data 
         */
        static void rx_callback(const struct device *dev, struct can_frame *frame, void *user_data);

        /**
         * @brief Get the instance object
         * 
         * @return YstechCharger* default instance of YstechCharger
         */
        static YstechCharger* get_instance();

        /**
         * @brief Destroy the Ystech Charger object
         * 
         */
        ~YstechCharger();

};


#endif //_CHARGE_CONTROLLER_YSTECH_CHARGER