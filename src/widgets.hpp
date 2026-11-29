#pragma once
#include "model.hpp"
#include <QWidget>
#include <QDoubleSpinBox>
#include <QStringList>
#include <QTabWidget>
#include <functional>
class QSlider;
class QDialog;class QVBoxLayout;class QPushButton;class QComboBox;class QCheckBox;class QFormLayout;
class QLabel;class QColor;
void setColorValuePreview(QLabel*,const QColor&);
// Only the active page determines height; the Dock owns vertical scrolling.
class ContentTabs final : public QTabWidget {
public:
    explicit ContentTabs(QWidget*parent=nullptr);
    void watchPages();
protected:
    bool eventFilter(QObject*,QEvent*) override;
private:
    bool pending=false;
    void scheduleHeight();void fitHeight();
};
// Inline widgets only: no native popup/tooltip surfaces on numeric hover.
class NumericSlider final : public QWidget {
public:
    NumericSlider(QDoubleSpinBox *field,bool discrete); void refresh(){sync();}
    void setSliderRange(double minimum,double maximum);
protected:
    bool eventFilter(QObject*,QEvent*) override;
private:
    QDoubleSpinBox *field;QSlider *slider;bool discrete;
    bool fixedRange=false;double sliderMinimum=0,sliderMaximum=0;
    void sync();
};
class SpatialTimeline final : public QWidget {
public:
    explicit SpatialTimeline(QWidget*parent=nullptr);
    QStringList names;std::vector<std::vector<double>> keys;double duration=6,position=0;int selected=0;
    std::function<void(int,double)> scrub;
    std::function<void(int,int,double)> moveKey;
    void refresh();
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
private:
    int dragTrack=-1,dragKey=-1;bool dragging=false;double pending=0;
    double timeAt(double x)const;double xAt(double t)const;
};
class StructurePreview final : public QWidget {
public:
    explicit StructurePreview(QWidget*parent=nullptr);
    spatial::StageModel model;int selected=-1;std::function<void(int)> select;
    int view=3;
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
private:
    std::vector<QPolygonF> shapes;
    std::vector<QRectF> labels;
};
// Owns one preview. A close request on the floating window docks that same widget.
class StructurePanel final : public QWidget {
public:
    explicit StructurePanel(StructurePreview*,QWidget*parent=nullptr);
    ~StructurePanel() override;
    std::function<void(const spatial::StageModel&)> previewDocument,applyDocument;
    std::function<void()> cancelPreview;
    void refresh(const spatial::StageModel&,int);
    void cancelCurrentPreview();
protected:
    bool eventFilter(QObject*,QEvent*) override;
private:
    StructurePreview*preview;QWidget*body;QVBoxLayout*bodyLayout;
    QWidget*content;QFormLayout*form;QComboBox*layerChoice,*viewChoice,*roleChoice,*referenceChoice,*fitChoice;
    QCheckBox*persistent;QDoubleSpinBox*depth,*worldWidth,*worldHeight,*anchorU,*anchorV;
    QLabel*referenceLabel,*actual,*state;QPushButton*align,*applyButton,*cancelButton,*unlink,*pixelSize;
    spatial::StageModel baseline,draft;std::string selectedId;int selected=-1;bool syncing=false,dirty=false,previewing=false,pixelSizing=false,clearApproved=false;
    void populateReferences();void loadFields();void updateAvailability();void showActual(const spatial::StageModel&);
    void changedDraft();bool prepare(bool detach=false);bool clearAnimationPrompt(const std::vector<size_t>&);
    QDialog*floating=nullptr;QPushButton*expand,*popout;
    void detach();void reattach();
};
