#pragma once
#include "data.h"
class QWidget;
enum class Edit { Survey, Frequency, Layers, Vertices };
bool editTable(QWidget *parent,Model &model,Edit type,int selected=0);
