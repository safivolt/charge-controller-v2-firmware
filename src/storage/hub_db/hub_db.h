#ifndef _CHARGE_CONTROLLER_HUB_DB_H
#define _CHARGE_CONTROLLER_HUB_DB_H

#include <map>
#include <cstdio>

/**
 * @brief Keys used to store data into the Hub APP Database
 * 
 */
typedef enum hub_db_keys {
    HUB_DB_KEY_BATTERY_TELEMETRY,
}hub_db_keys_t;

/**
 * @brief Base class for the Hub DB data
 */
class HubData {
    public:       
        virtual ~HubData() {}
};

template <typename T>
class HubDataPoint : public HubData {
    public:
        /**
         * @brief Stored data
         */
        T data;

        /**
         * @brief Construct a new Hub Data Point object
         * @param data data to store in the object
         */
        HubDataPoint(T data): data(data){

        }
};


class HubDataStore {

    private:
        /**
         * @brief Map to store the hub data, serves as a DB
         */
        std::map<unsigned int, std::shared_ptr<HubData>> _hub_db;

    public:

        /**
         * @brief Add or update a data point
         */
        template<typename T>
        void set(unsigned int key, const T& value)
        {
            _hub_db[key] = std::make_shared<HubDataPoint<T>>(value);
    
        }

        /**
         * @brief Get a pointer to stored data
         */
        template<typename T>
        T* get(unsigned int key)
        {
            auto it = _hub_db.find(key);

            if (it == _hub_db.end()) {
                return nullptr;
            }

            auto* dataPoint = dynamic_cast<HubDataPoint<T>*>(it->second.get());

            if (!dataPoint) {
                return nullptr;
            }

            return &dataPoint->data;
        }

        /**
         * @brief Check if key exists
         */
        bool exists(unsigned int key) const
        {
            return _hub_db.find(key) != _hub_db.end();
        }

        /**
         * @brief Remove a key
         */
        void remove(unsigned int key)
        {
            _hub_db.erase(key);
        }

        /**
         * @brief Clear the entire DB
         */
        void clear()
        {
            _hub_db.clear();
        }
        
        /**
         * @brief Get the instance object
         * 
         * @return HubDataStore* Default instance of the hub data store
         */
        static HubDataStore* get_instance(){
            static HubDataStore _hub_data_store;
            return &_hub_data_store;
        }

};


#endif //_CHARGE_CONTROLLER_HUB_DB_H