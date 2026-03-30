#include "reciver.h"

DataHub& DataHub::instance() {
    static DataHub instance;
    return instance;
}

DataHub::DataHub() : QObject(nullptr) {}

