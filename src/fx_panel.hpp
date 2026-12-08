#pragma once
#include "model.hpp"
#include "timeline_object.hpp"
#include <QWidget>
#include <QPointer>
#include <functional>
class QVBoxLayout;
class QToolButton;
class QScrollArea;
class QColorDialog;
class GeneratorsPanel;
class FxPanel final : public QWidget {
public:
 explicit FxPanel(spatial::StageModel*,QWidget*parent=nullptr);
 ~FxPanel() override;
 std::function<void()> changed;
 std::function<bool(const std::string&,const std::string&,const std::string&,double)> editParameter;
 std::function<bool(const std::string&,double)> editStageParameter;
 std::function<bool(const std::string&,const std::string&,double)> editGeneratorParameter;
 std::function<void(const spatial::TimelineRef&)> selectAnimation;
 std::function<void(const spatial::StageModel&)> previewDocument,applyDocument;
 std::function<void(const spatial::StageModel&)> cancelPreview;
 void syncEvaluatedValues();
 void cancelColorEdit();
 void refresh(bool force=false);
 void setDocument(const QString&);
private:
 spatial::StageModel*model;QVBoxLayout*column;QWidget*cards=nullptr;QString signature,document;
 QPointer<QColorDialog> colorDialog;
 uint64_t colorDocument=0;
 std::vector<std::function<void()>> valueRefreshers;
 QPointer<GeneratorsPanel> generators;
 std::vector<QPointer<GeneratorsPanel>> layerGenerators;
 GeneratorsPanel* makeGeneratorPanel(const std::string& owner,QWidget* parent);
 QToolButton*generatorFold;
 QScrollArea*scroll;
 bool stageAttached=false;
 QString searchText;bool enabledOnly=false;
 spatial::Layer*layer(const std::string&);
 QString layoutSignature(const spatial::StageModel* = nullptr) const;
 void rebuild();void addObject();
 void buildParameters(const std::string&,const std::string&,QWidget*);
 void apply(spatial::StageModel);
};
