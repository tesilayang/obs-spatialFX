#pragma once
#include <QWidget>
#include <functional>
#include "stage.hpp"
class CameraEditor;
class QAction;
namespace spatial {struct StageModel;}
class CameraPanel final:public QWidget {
public:
    CameraPanel(spatial::StageModel*,CameraEditor*,std::function<spatial::StageStats()>,QWidget*);
    ~CameraPanel()override;
    void refresh();
    void resetDocument();
    void stopPreview();
    QAction* clipAction()const;
    std::function<void(const spatial::Camera*)> previewCamera;
    std::function<void()> revealLayers;
protected:
    void hideEvent(QHideEvent*) override;
private:
    struct Ui;Ui*ui;
};
