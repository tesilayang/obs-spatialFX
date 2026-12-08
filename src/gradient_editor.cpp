#include "gradient_editor.hpp"
#include <QColorDialog>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace spatial {
namespace {
QColor stopColor(const GradientStop&s){return QColor::fromRgbF(float(s.color.x),float(s.color.y),float(s.color.z),float(s.alpha));}
void assignColor(GradientStop&s,const QColor&c){s.color={c.redF(),c.greenF(),c.blueF()};s.alpha=c.alphaF();}
}
class GradientBar final:public QWidget {
 GradientEditor*editor;
 Gradient original;
 bool dragging=false;
 double at(double x)const{return std::clamp((x-8)/std::max(1,width()-16),0.0,1.0);}
 double xFor(double position)const{return 8+position*std::max(1,width()-16);}
public:
 explicit GradientBar(GradientEditor*e):QWidget(e),editor(e){setObjectName("spatial.gradient.bar");setMinimumHeight(43);setFocusPolicy(Qt::StrongFocus);setToolTip(QString::fromUtf8("点击色带添加色标；拖动调整位置；Delete 删除色标；Esc 取消拖动。"));}
 bool isDragging()const{return dragging;}
protected:
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);QRect band(8,3,std::max(1,width()-16),24);
  p.setClipRect(band);
  for(int y=band.top();y<=band.bottom();y+=6)for(int x=band.left();x<=band.right();x+=6)p.fillRect(x,y,6,6,((x-band.left())/6+(y-band.top())/6)%2?QColor(90,90,90):QColor(150,150,150));
  QImage image(256,1,QImage::Format_RGBA8888);
  for(int x=0;x<256;++x){auto c=sampleGradient(editor->value,double(x)/255);image.setPixelColor(x,0,QColor::fromRgbF(float(c.color.x),float(c.color.y),float(c.color.z),float(c.alpha)));}
  p.drawImage(band,image);p.setClipping(false);p.setPen(palette().color(QPalette::Mid));p.drawRect(band);
  p.setRenderHint(QPainter::Antialiasing);
  for(const auto&s:editor->value.stops){double x=xFor(s.position);QPolygonF triangle;triangle<<QPointF(x,27)<<QPointF(x-6,40)<<QPointF(x+6,40);p.setBrush(stopColor(s));p.setPen(QPen(s.id==editor->selected?palette().color(QPalette::Highlight):palette().color(QPalette::Text),s.id==editor->selected?2:1));p.drawPolygon(triangle);}
 }
 void mousePressEvent(QMouseEvent*event)override{
  if(editor->readOnly||event->button()!=Qt::LeftButton)return;
  setFocus();double x=event->position().x(),best=9;std::string hit;
  for(const auto&s:editor->value.stops){double distance=std::abs(x-xFor(s.position));if(distance<=best){best=distance;hit=s.id;}}
  if(!hit.empty()){editor->selectStop(hit);original=editor->value;dragging=true;return;}
  if(event->position().y()>27)return;
  auto id=addGradientStop(editor->value,at(x));if(id.empty())return;editor->selectStop(id);editor->publish();
 }
 void mouseMoveEvent(QMouseEvent*event)override{
  if(!dragging||editor->readOnly)return;if(auto*s=editor->selectedStop()){s->position=at(event->position().x());normalizeGradient(editor->value);editor->publish(true);}
 }
 void mouseReleaseEvent(QMouseEvent*event)override{if(dragging&&event->button()==Qt::LeftButton){dragging=false;editor->publish();}}
 void keyPressEvent(QKeyEvent*event)override{
  if(editor->readOnly)return;
  if(event->key()==Qt::Key_Escape&&dragging){dragging=false;editor->value=original;editor->refresh();if(editor->cancelled)editor->cancelled(original);return;}
  if(event->key()==Qt::Key_Delete&&removeGradientStop(editor->value,editor->selected)){editor->selectStop(editor->value.stops.front().id);editor->publish();return;}
  QWidget::keyPressEvent(event);
 }
};
GradientEditor::GradientEditor(QWidget*parent):QWidget(parent){
 setObjectName("spatial.gradient.editor");auto*layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,0,0);layout->setSpacing(3);
 bar=new GradientBar(this);layout->addWidget(bar);
 auto*coordinates=new QHBoxLayout;coordinates->setSpacing(5);coordinates->addWidget(new QLabel(QString::fromUtf8("位置"),this));
 position=new QDoubleSpinBox(this);position->setObjectName("spatial.gradient.position");position->setRange(0,100);position->setDecimals(2);position->setSingleStep(.01);position->setSuffix("%");position->setKeyboardTracking(false);coordinates->addWidget(position,1);
 coordinates->addWidget(new QLabel(QString::fromUtf8("透明度"),this));alpha=new QDoubleSpinBox(this);alpha->setObjectName("spatial.gradient.alpha");alpha->setRange(0,100);alpha->setDecimals(2);alpha->setSingleStep(.01);alpha->setSuffix("%");alpha->setKeyboardTracking(false);coordinates->addWidget(alpha,1);
 for(auto* number:{position,alpha}){
  number->setButtonSymbols(QAbstractSpinBox::NoButtons);
  number->setStyleSheet("QDoubleSpinBox { min-height:0; padding:0px 3px; border:1px solid palette(mid); }"
                       "QDoubleSpinBox:focus { border-color:palette(highlight); }");
  number->setMinimumWidth(number->fontMetrics().horizontalAdvance("100.00%")+12);
 }
 layout->addLayout(coordinates);
 auto* actions=new QHBoxLayout;actions->setSpacing(5);
 remove=new QPushButton(QString::fromUtf8("删除"),this);remove->setObjectName("spatial.gradient.delete");actions->addWidget(remove);
 reverse=new QPushButton(QString::fromUtf8("反向"),this);reverse->setObjectName("spatial.gradient.reverse");actions->addWidget(reverse);layout->addLayout(actions);
 auto*color=new QHBoxLayout;color->setSpacing(5);hex=new QLineEdit(this);hex->setObjectName("spatial.gradient.hex");hex->setMaxLength(9);hex->setToolTip(QString::fromUtf8("#AARRGGBB；也可输入 #RRGGBB"));color->addWidget(hex,1);choose=new QPushButton(QString::fromUtf8("选择颜色"),this);choose->setObjectName("spatial.gradient.choose");color->addWidget(choose);layout->addLayout(color);
 connect(position,&QDoubleSpinBox::valueChanged,this,[this](double v){if(refreshing)return;if(auto*s=selectedStop()){s->position=v/100;normalizeGradient(value);publish();}});
 connect(alpha,&QDoubleSpinBox::valueChanged,this,[this](double v){if(refreshing)return;if(auto*s=selectedStop()){s->alpha=v/100;publish();}});
 connect(remove,&QPushButton::clicked,this,[this]{if(removeGradientStop(value,selected)){selectStop(value.stops.front().id);publish();}});
 connect(reverse,&QPushButton::clicked,this,[this]{reverseGradient(value);publish();});
 connect(hex,&QLineEdit::editingFinished,this,[this]{if(readOnly||refreshing)return;const QColor c(hex->text().trimmed());if(c.isValid()){if(auto*s=selectedStop()){assignColor(*s,c);publish();}}else refresh();});
 connect(choose,&QPushButton::clicked,this,[this]{chooseColor();});refresh();
}
GradientEditor::~GradientEditor(){if(colorDialog){colorDialog->disconnect(this);colorDialog->close();}}
void GradientEditor::setGradient(const Gradient&g){if(value==g)return;value=g;normalizeGradient(value);if(!selectedStop())selected=value.stops.front().id;refresh();}
void GradientEditor::setReadOnly(bool yes){readOnly=yes;if(yes&&colorDialog)colorDialog->reject();refresh();}
bool GradientEditor::isEditing()const{return colorDialog||bar->isDragging();}
GradientStop*GradientEditor::selectedStop(){for(auto&s:value.stops)if(s.id==selected)return &s;return nullptr;}
void GradientEditor::selectStop(const std::string&id){auto it=std::find_if(value.stops.begin(),value.stops.end(),[&](const auto&s){return s.id==id;});if(it==value.stops.end())return;bool changed=selected!=id;selected=id;refresh();if(changed&&selectedStopChanged)selectedStopChanged(selected);}
void GradientEditor::refresh(){
 refreshing=true;auto*s=selectedStop();if(!s){selected=value.stops.front().id;s=selectedStop();}
 position->setValue(s->position*100);alpha->setValue(s->alpha*100);QColor c=stopColor(*s);hex->setText(c.name(QColor::HexArgb).toUpper());
 QColor opaque=c;opaque.setAlpha(255);const QString text=opaque.lightnessF()>.55?"#101010":"#FFFFFF";hex->setStyleSheet(QString("QLineEdit { background-color: %1; color: %2; }").arg(opaque.name(),text));
 position->setEnabled(!readOnly);alpha->setEnabled(!readOnly);hex->setReadOnly(readOnly);choose->setEnabled(!readOnly);remove->setEnabled(!readOnly&&value.stops.size()>2);reverse->setEnabled(!readOnly);bar->update();refreshing=false;
}
void GradientEditor::publish(bool preview){refresh();if(preview){if(previewChanged)previewChanged(value);}else if(committed)committed(value);}
void GradientEditor::chooseColor(){
 if(readOnly||colorDialog)return;auto*s=selectedStop();if(!s)return;const Gradient original=value;const std::string id=selected;
 auto*dialog=new QColorDialog(stopColor(*s),this);colorDialog=dialog;dialog->setObjectName("spatial.gradient.color-dialog");dialog->setWindowTitle(QString::fromUtf8("色标颜色 · 实时预览"));dialog->setOption(QColorDialog::DontUseNativeDialog);dialog->setOption(QColorDialog::ShowAlphaChannel);dialog->setWindowModality(Qt::WindowModal);dialog->setAttribute(Qt::WA_DeleteOnClose);
 connect(dialog,&QColorDialog::currentColorChanged,this,[this,id](const QColor&c){if(!c.isValid())return;for(auto&stop:value.stops)if(stop.id==id){assignColor(stop,c);publish(true);break;}});
 connect(dialog,&QColorDialog::accepted,this,[this]{colorDialog=nullptr;publish();});
 connect(dialog,&QColorDialog::rejected,this,[this,original]{colorDialog=nullptr;value=original;refresh();if(cancelled)cancelled(original);});
 dialog->open();
}
}
