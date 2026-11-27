#pragma once
#include <QDialog>

// Start-up dialog: pick CAMBOX or COMMON RAIL before the main window opens.
class ModePicker : public QDialog
{
    Q_OBJECT
public:
    enum Choice { None, CamBox, CommonRail };
    explicit ModePicker(QWidget* parent = nullptr);
    Choice choice() const { return m_choice; }
private:
    Choice m_choice = None;
};
