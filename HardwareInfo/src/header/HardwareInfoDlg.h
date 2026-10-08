
// HardwareInfoDlg.h : header file
//

#pragma once
#include "CPUPage.h"
#include "GraphicsPage.h"


// CHardwareInfoDlg dialog
class CHardwareInfoDlg : public CDialog
{
// Construction
public:
	CHardwareInfoDlg(CWnd* pParent = nullptr);	// standard constructor

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_HARDWAREINFO_DIALOG };
#endif

	protected:
	virtual void DoDataExchange(CDataExchange* pDX);	// DDX/DDV support


// Implementation
protected:
	HICON m_hIcon;

	// Generated message map functions
	virtual BOOL OnInitDialog();
	afx_msg void OnPaint();
	afx_msg HCURSOR OnQueryDragIcon();
	DECLARE_MESSAGE_MAP()
public:
	CListBox m_Pages;
	afx_msg void OnChangePages();

private:
	CPUPage m_CPUPage;
    GraphicsPage m_GraphicsPage;
};
