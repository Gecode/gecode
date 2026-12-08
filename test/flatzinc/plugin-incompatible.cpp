#include <QObject>

// A real Qt module with the old ABI, used only to verify a useful diagnostic.
class IncompatiblePlugin : public QObject {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.gecode.FlatZinc.BranchPlugin/1.0")
};

#include "plugin-incompatible.moc"
