#include "editor.hpp"
#include <obs.h>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QApplication>
#include <algorithm>
#include <cmath>
using namespace spatial;
namespace {QString u(const char*s){return QString::fromUtf8(s);}constexpr int labelWidth=180,rowHeight=27,header=32;
bool same(const KeyRef&a,const KeyRef&b){return a.object==b.object&&a.parameter==b.parameter&&a.time==b.time;}}
TimelineWidget::TimelineWidget(StageModel*m,QWidget*p):QWidget(p),model(m){
 setObjectName("spatial.timeline32");setMinimumWidth(300);setFocusPolicy(Qt::StrongFocus);setMouseTracking(true);
 vertical=new QScrollBar(Qt::Vertical,this);horizontal=new QScrollBar(Qt::Horizontal,this);
 vertical->setObjectName("spatial.tracks381");horizontal->setObjectName("spatial.time381");
 vertical->setPageStep(10);
 connect(vertical,&QScrollBar::valueChanged,this,[this](int row){firstRow=row;update();});
 connect(horizontal,&QScrollBar::valueChanged,this,[this](int value){
  viewStart=scrollLimit*value/std::max(1,horizontal->maximum());update();
 });
 rebuild();
}
void TimelineWidget::remapLayers(int from,int to){auto map=[&](int i){return remapTimelineLayer(i,from,to);};for(auto&i:collapsed)i=map(i);for(auto&i:knownObjects)i=map(i);active=map(active);}
double TimelineWidget::xAt(double t)const{return labelWidth+(t-viewStart)/viewSpan*std::max(1,width()-labelWidth-12);}
double TimelineWidget::timeAt(double x)const{return std::max(0.0,viewStart+(x-labelWidth)/std::max(1,width()-labelWidth-12)*viewSpan);}
double TimelineWidget::snap(double t)const{if(!snapping)return toSeconds(toTime(t));obs_video_info v{};if(obs_get_video_info(&v)&&v.fps_num&&v.fps_den)return std::round(t*v.fps_num/v.fps_den)*v.fps_den/v.fps_num;return t;}
int TimelineWidget::rowAt(double y)const{return firstRow+int((y-header)/rowHeight);}
void TimelineWidget::rebuild(){
 auto objects=timelineObjects(*model);rows.clear();for(const auto&o:objects){if((layersOnly&&o.handle==-1)||(cameraOnly&&o.handle!=-1))continue;if(o.handle==0)setProperty("firstLayerRow",int(rows.size()));if(std::find(knownObjects.begin(),knownObjects.end(),o.handle)==knownObjects.end()){knownObjects.push_back(o.handle);if(o.handle!=widescreenHandle)collapsed.push_back(o.handle);}QString name=QString::fromStdString(o.label)+(o.enabled?QString():u(" · 已停用"));rows.push_back({o.handle,"",name,true});if(std::find(collapsed.begin(),collapsed.end(),o.handle)!=collapsed.end())continue;for(const auto&p:timelineParameters(*model,o.handle))rows.push_back({o.handle,p.id,QString::fromStdString(p.label),false});}
 vertical->setRange(0,std::max(0,int(rows.size())-10));vertical->setVisible(vertical->maximum()>0);
 const int needed=header+std::min(10,int(rows.size()))*rowHeight;
 if(minimumHeight()!=needed||maximumHeight()!=needed){setFixedHeight(needed);updateGeometry();}syncView();}
std::vector<KeyRef> TimelineWidget::keys(const Row&r)const{std::vector<KeyRef> result;auto&a=objectAnimation(*model,r.object);for(auto&pair:a){if((!r.summary&&pair.first!=r.param)||!timelineParameterVisible(*model,r.object,pair.first))continue;const auto&v=pair.second.keys();auto i=std::lower_bound(v.begin(),v.end(),toTime(viewStart),[](const auto&k,TimeUs t){return k.time<t;});for(;i!=v.end()&&i->time<=toTime(viewStart+viewSpan);++i)result.push_back({r.object,pair.first,i->time});}return result;}
void TimelineWidget::revealObject(int handle){
 collapsed.erase(std::remove(collapsed.begin(),collapsed.end(),handle),collapsed.end());
 rebuild();
 auto it=std::find_if(rows.begin(),rows.end(),[handle](const Row&r){return r.object==handle&&r.summary;});
 if(it==rows.end())return;
 const int row=int(it-rows.begin());
 // Leave space for the parameter directly below the selected object.
 if(row<firstRow||row+1>=firstRow+vertical->pageStep())vertical->setValue(row);
}
void TimelineWidget::syncView(){
 // Normalize long projects to the integer scrollbar without quantizing key times.
 QSignalBlocker block(horizontal);
 scrollLimit=std::max({viewStart,6.-viewSpan,toSeconds(contentEnd(*model))-viewSpan,viewSpan});
 constexpr int units=10000000;
 horizontal->setRange(0,units);
 horizontal->setPageStep(std::max(1,qRound(units*viewSpan/scrollLimit)));
 horizontal->setSingleStep(std::max(1,horizontal->pageStep()/20));
 horizontal->setValue(qRound(units*viewStart/scrollLimit));update();
}
void TimelineWidget::zoom(double factor,double anchor){
 if(anchor<0)anchor=(labelWidth+width()-12)*.5;
 anchor=std::clamp(anchor,double(labelWidth),double(width()-12));
 double at=timeAt(anchor);viewSpan=std::clamp(viewSpan*factor,.01,9e12);
 viewStart=std::max(0.0,at-(anchor-labelWidth)/std::max(1,width()-labelWidth-12)*viewSpan);syncView();
}
void TimelineWidget::pan(double seconds){viewStart=std::max(0.0,viewStart+seconds);syncView();}
void TimelineWidget::reveal(double t){if(t<viewStart||t>viewStart+viewSpan){viewStart=std::max(0.0,t-viewSpan*.2);syncView();}else update();}
void TimelineWidget::fit(){viewStart=0;viewSpan=std::max(6.0,toSeconds(contentEnd(*model))*1.05);syncView();}
void TimelineWidget::paintEvent(QPaintEvent*){
 QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.fillRect(rect(),QColor("#19222f"));p.fillRect(0,0,labelWidth,height(),QColor("#202b3b"));
 p.setPen(QColor("#b3c6dc"));p.drawText(8,21,u("对象 / 参数"));double raw=viewSpan/6,step=std::pow(10.0,std::floor(std::log10(raw)));if(raw/step>5)step*=10;else if(raw/step>2)step*=5;else if(raw/step>1)step*=2;
 int nextLabel=labelWidth;
 const double firstTick=std::ceil(viewStart/step)*step;
 for(int tick=0;tick<16;++tick){
  const double t=firstTick+tick*step;if(t>viewStart+viewSpan)break;
  const int x=int(xAt(t));p.setPen(QColor("#344256"));p.drawLine(x,header,x,height());p.setPen(QColor("#c5d6ec"));QString text=t>=3600?QString::number(t/3600,'f',2)+"h":t>=60?QString::number(t/60,'f',2)+"m":QString::number(t,'f',step<1?3:1)+"s";
  // Keep the grid and time scale stable. Only skip labels whose text would collide.
  const int labelPixels=p.fontMetrics().horizontalAdvance(text)+2;
  const int left=std::min(width()-labelPixels-2,std::max(labelWidth,x-labelPixels/2));
  if(left<nextLabel)continue;
  p.drawText(QRect(left,2,labelPixels,26),Qt::AlignCenter,text);
  nextLabel=left+labelPixels+6;
 }
 p.save();p.setClipRect(labelWidth,header,width()-labelWidth,height()-header);for(auto t:candidates){double x=xAt(toSeconds(t));if(x<labelWidth||x>width())continue;p.setPen(QPen(QColor(125,156,190,100),1,Qt::DashLine));p.drawLine(QPointF(x,header),QPointF(x,height()));}p.restore();
 for(int i=firstRow;i<int(rows.size())&&header+(i-firstRow)*rowHeight<height();++i){const auto&r=rows[size_t(i)];int y=header+(i-firstRow)*rowHeight;if(r.object==active&&(parameter==r.param||r.summary))p.fillRect(0,y,width(),rowHeight,QColor("#304862"));p.setPen(QColor("#354356"));p.drawLine(0,y+rowHeight,width(),y+rowHeight);p.setPen(objectLocked(*model,r.object)?QColor("#84909d"):QColor("#deebf7"));QString name=(r.summary?(std::find(collapsed.begin(),collapsed.end(),r.object)!=collapsed.end()?u("▸ "):u("▾ ")):u("   "))+r.label+(r.summary&&objectLocked(*model,r.object)?u(" 🔒"):"");p.drawText(QRect(6,y,labelWidth-12,rowHeight),Qt::AlignVCenter,p.fontMetrics().elidedText(name,Qt::ElideRight,labelWidth-12));
  p.save();p.setClipRect(labelWidth,y,width()-labelWidth,rowHeight);std::string target=r.object==-1?"camera":geometryObject(r.object)?model->geometries[size_t(-3-r.object)].instanceId:r.object>=0?model->layers[size_t(r.object)].instanceId:"";
  for(const auto&b:model->motionBlocks){if(!b.enabled||(!(b.camera&&r.object==-1)&&b.targetId!=target)||b.end<toTime(viewStart)||b.start>toTime(viewStart+viewSpan))continue;bool channel=r.summary;for(const auto&c:b.channels)if(c.parameter==r.param)channel=true;if(!channel)continue;double x0=std::max(double(labelWidth),xAt(toSeconds(b.start))),x1=std::min(double(width()),xAt(toSeconds(b.end)));p.setPen(QColor("#688dd5"));p.setBrush(QColor(93,99,195,90));p.drawRoundedRect(QRectF(x0,y+4,std::max(1.0,x1-x0),rowHeight-8),3,3);if(r.summary){p.setPen(QColor("#c6c8ff"));p.drawText(QRectF(x0+5,y,x1-x0-8,rowHeight),Qt::AlignVCenter,p.fontMetrics().elidedText(QString::fromStdString(b.label),Qt::ElideRight,int(std::max(0.0,x1-x0-8))));}if(b.period>0){double period=toSeconds(b.period),start=toSeconds(b.start);double n=std::max(1.0,std::ceil((viewStart-start)/period));double stride=std::max(1.0,std::ceil(viewSpan/period/150.0));for(int count=0;count<152;++count,n+=stride){double t=start+n*period;if(t>toSeconds(b.end)||t>viewStart+viewSpan)break;double x=xAt(t);p.drawLine(QPointF(x,y+6),QPointF(x,y+rowHeight-6));}}}
  for(const auto&k:keys(r)){bool selected=std::any_of(selection.begin(),selection.end(),[&](auto&s){return same(k,s);});TimeUs time=k.time+(dragging&&selected?delta:0);QPointF c(xAt(toSeconds(time)),y+rowHeight*.5);QPolygonF d;d<<c+QPointF(0,-5)<<c+QPointF(5,0)<<c+QPointF(0,5)<<c+QPointF(-5,0);p.setPen(selected?QColor("#fff2c0"):QColor("#e5b962"));p.setBrush(r.summary?Qt::NoBrush:QBrush(selected?QColor("#ffe2a0"):QColor("#d7a954")));p.drawPolygon(d);}p.restore();
 }
 if(reordering&&reorderTo>=0){auto it=std::find_if(rows.begin(),rows.end(),[&](const Row&r){return r.summary&&r.object==reorderTo;});if(it!=rows.end()){int y=header+(int(it-rows.begin())-firstRow)*rowHeight+(reorderTo>reorderFrom?rowHeight:0);p.setPen(QPen(QColor("#4cddce"),3));p.drawLine(22,y,width(),y);}}
 const double x=xAt(toSeconds(position));if(x>=labelWidth&&x<=width()){p.setPen(QPen(QColor("#4cddce"),2));p.drawLine(QPointF(x,27),QPointF(x,height()));}if(rubber){p.setPen(QPen(QColor("#81bbef"),1,Qt::DashLine));p.setBrush(QColor(80,130,200,30));p.drawRect(QRectF(origin,current).normalized());}
}
void TimelineWidget::mousePressEvent(QMouseEvent*e){setFocus();selectedLayerId.clear();reorderFrom=reorderTo=-1;reordering=false;origin=current=e->position();if(e->button()==Qt::MiddleButton){panning=true;return;}if(e->button()==Qt::RightButton){int n=rowAt(origin.y());if(origin.y()>=header&&n>=0&&size_t(n)<rows.size()){auto r=rows[size_t(n)];if(context)context(r.object,r.param,e->globalPosition().toPoint());}else if(context)context(invalidTimelineObject,"",e->globalPosition().toPoint());return;}if(e->button()!=Qt::LeftButton)return;if(origin.y()<header){selection.clear();position=toTime(snap(timeAt(origin.x())));if(seek)seek(position);dragging=false;return;}int n=rowAt(origin.y());if(n<0||size_t(n)>=rows.size()){selection.clear();update();return;}const auto&r=rows[size_t(n)];active=r.object;parameter=r.param;if(origin.x()<22&&r.summary){auto i=std::find(collapsed.begin(),collapsed.end(),r.object);if(i==collapsed.end())collapsed.push_back(r.object);else collapsed.erase(i);rebuild();return;}if(origin.x()<labelWidth)selection.clear();
 if(r.summary&&r.object>=0&&size_t(r.object)<model->layers.size())selectedLayerId=model->layers[r.object].instanceId;
 if(select)select(r.object,r.param);if(origin.x()<labelWidth){if(r.summary&&r.object>=0&&origin.x()>=22)reorderFrom=r.object;update();return;}
 std::vector<KeyRef> hit;for(auto&k:keys(r))if(std::abs(xAt(toSeconds(k.time))-origin.x())<8){hit.push_back(k);if(!r.summary)break;}
 if(hit.empty()){if(!(e->modifiers()&Qt::ControlModifier))selection.clear();rubber=true;update();return;}
 selectedLayerId.clear();const auto t=hit.front().time;if(r.summary){hit.erase(std::remove_if(hit.begin(),hit.end(),[&](const auto&key){return key.time!=t;}),hit.end());}
 bool already=std::any_of(selection.begin(),selection.end(),[&](auto&s){return same(s,hit.front());});if(!(e->modifiers()&(Qt::ControlModifier|Qt::ShiftModifier))&&!already)selection.clear();for(auto&k:hit)if(std::none_of(selection.begin(),selection.end(),[&](auto&s){return same(k,s);}))selection.push_back(k);
 position=t;delta=0;dragging=true;if(seek)seek(t);update();
}
void TimelineWidget::mouseMoveEvent(QMouseEvent*e){current=e->position();if(reorderFrom>=0&&(e->buttons()&Qt::LeftButton)){if(!reordering&&(current-origin).manhattanLength()>=QApplication::startDragDistance())reordering=true;if(reordering){int row=rowAt(current.y());reorderTo=row>=0&&size_t(row)<rows.size()&&rows[size_t(row)].object>=0?rows[size_t(row)].object:-1;update();}return;}if(panning){pan(-(current.x()-origin.x())*viewSpan/std::max(1,width()-labelWidth));origin=current;return;}if(dragging&&!model->keyPositionsLocked){delta=toTime(snap(timeAt(current.x())))-toTime(snap(timeAt(origin.x())));TimeUs minimum=INT64_MAX;for(auto&k:selection)minimum=std::min(minimum,k.time);delta=std::max(delta,-minimum);update();}else if(rubber)update();else if(e->buttons()&Qt::LeftButton&&origin.y()<header){position=toTime(snap(timeAt(current.x())));if(seek)seek(position);}}
void TimelineWidget::mouseReleaseEvent(QMouseEvent*){int from=reorderFrom,to=reorderTo;bool reordered=reordering;reorderFrom=reorderTo=-1;reordering=false;panning=false;if(reordered){selectedLayerId.clear();dragging=rubber=false;delta=0;if(from>=0&&to>=0&&from!=to&&reorder)reorder(from,to);update();return;}if(dragging&&delta&&move)move(selection,delta);if(rubber){if((current-origin).manhattanLength()>=QApplication::startDragDistance())selectedLayerId.clear();QRectF box=QRectF(origin,current).normalized();for(int i=firstRow;i<int(rows.size())&&header+(i-firstRow)*rowHeight<height();++i){const auto&r=rows[size_t(i)];if(r.summary)continue;for(auto&k:keys(r))if(box.contains(QPointF(xAt(toSeconds(k.time)),header+(i-firstRow+.5)*rowHeight)))if(std::none_of(selection.begin(),selection.end(),[&](auto&s){return same(k,s);}))selection.push_back(k);}}dragging=rubber=false;delta=0;setProperty("selectedKeyCount",int(selection.size()));update();if(select)select(active,parameter);}
void TimelineWidget::mouseDoubleClickEvent(QMouseEvent*e){if(e->position().x()<labelWidth)return;int i=rowAt(e->position().y());if(i<0||size_t(i)>=rows.size())return;active=rows[size_t(i)].object;parameter=rows[size_t(i)].param;if(select)select(active,parameter);if(seek)seek(toTime(snap(timeAt(e->position().x()))));if(record)record();}
void TimelineWidget::wheelEvent(QWheelEvent*e){
 const auto mods=e->modifiers();
 const auto wheelDelta=e->pixelDelta().isNull()?e->angleDelta():e->pixelDelta();
 const double steps=(wheelDelta.y()?wheelDelta.y():wheelDelta.x())/(e->pixelDelta().isNull()?120.:double(rowHeight));
 if(mods==Qt::ControlModifier)zoom(std::pow(.8,steps),e->position().x());
 else if(mods==Qt::AltModifier)pan(-steps*viewSpan*.12);
 else if(mods!=Qt::NoModifier){e->accept();return;}
 else if(vertical->maximum()){
  wheelRows-=steps;int count=int(wheelRows);wheelRows-=count;
  vertical->setValue(firstRow+count);
 }else{e->ignore();return;}
 e->accept();
}
bool TimelineWidget::event(QEvent*e){if(e->type()==QEvent::ShortcutOverride){auto*k=static_cast<QKeyEvent*>(e);if(k->key()==Qt::Key_Delete||k->matches(QKeySequence::Copy)||k->matches(QKeySequence::Paste)){e->accept();return true;}}return QWidget::event(e);}
void TimelineWidget::keyPressEvent(QKeyEvent*e){if(e->key()==Qt::Key_Delete){
 if(e->isAutoRepeat()||e->modifiers()!=Qt::NoModifier)return;
 if(!selection.empty()){if(remove)remove();}
 else if(!selectedLayerId.empty()&&removeLayer){const auto id=selectedLayerId;removeLayer(id);}
 }else if(e->matches(QKeySequence::Copy)&&copy)copy();else if(e->matches(QKeySequence::Paste)&&paste)paste();else QWidget::keyPressEvent(e);}
