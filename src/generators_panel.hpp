#pragma once
#include "model.hpp"
#include <QPointer>
#include <QWidget>
#include <array>
#include <functional>
class QColorDialog;
class QShowEvent;
class QVBoxLayout;

class GeneratorsPanel final : public QWidget {
public:
 explicit GeneratorsPanel(spatial::StageModel*, const std::string& owner = {}, QWidget* parent = nullptr);
 ~GeneratorsPanel() override;
 std::function<void()> changed;
 std::function<bool(const std::string&,const std::string&,double)> editParameter;
 std::function<void(const spatial::StageModel&)> applyDocument,previewDocument,cancelPreview;
 std::function<void(const std::string&)> selectAnimation;
 void refresh();
 void setFilter(const QString& text, bool onlyActive);
 void syncEvaluatedValues();
 void cancelColorEdit();
protected:
 void showEvent(QShowEvent*) override;
private:
 using Update = std::function<void(const spatial::Generator&)>;
 struct TypeRow {
  QString signature;
  QWidget* widget = nullptr;
  std::map<std::string,std::vector<Update>> updates;
 };
 spatial::StageModel* model;
 std::string ownerId;
 QVBoxLayout* column;
 std::array<TypeRow,spatial::kGeneratorTypeCount> rows{};
 QPointer<QColorDialog> colorDialog;
 QString search;
 bool enabledOnly=false;
 spatial::Generator* find(const std::string&);
 void apply(spatial::StageModel);
 void create(spatial::GeneratorType);
 void remove(const std::string&);
 void numeric(const std::string&,const std::string&,double);
 void editColor(const std::string&,bool);
 void buildParameters(QWidget*,const spatial::Generator&,std::vector<Update>&);
};
