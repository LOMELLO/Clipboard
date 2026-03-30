#ifndef DATAHUB_H
#define DATAHUB_H

#include <QObject>
#include <QStringList>

class DataHub : public QObject {
    Q_OBJECT
public:
    static DataHub& instance();

signals:
    void dataReceived(QStringList ips);

private:
    DataHub();   
};

#endif
