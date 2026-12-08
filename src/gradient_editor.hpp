#pragma once
#include "gradient.hpp"
#include <QWidget>
#include <functional>
class QDoubleSpinBox;
class QLineEdit;
class QPushButton;
class QColorDialog;
namespace spatial {
class GradientBar;
class GradientEditor : public QWidget {
public:
 explicit GradientEditor(QWidget*parent=nullptr);
 ~GradientEditor()override;
 void setGradient(const Gradient&);
 const Gradient&gradient()const{return value;}
 void setReadOnly(bool);
 bool isEditing()const;
 const std::string&selectedStopId()const{return selected;}
 void selectStop(const std::string&);
 std::function<void(const Gradient&)> previewChanged,committed,cancelled;
 std::function<void(const std::string&)> selectedStopChanged;
private:
 friend class GradientBar;
 Gradient value;
 std::string selected="a";
 bool readOnly=false,refreshing=false;
 GradientBar*bar=nullptr;
 QDoubleSpinBox*position=nullptr,*alpha=nullptr;
 QLineEdit*hex=nullptr;
 QPushButton*choose=nullptr,*remove=nullptr,*reverse=nullptr;
 QColorDialog*colorDialog=nullptr;
 void refresh();
 GradientStop*selectedStop();
 void publish(bool preview=false);
 void chooseColor();
};
}
