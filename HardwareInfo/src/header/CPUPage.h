#pragma once
#include "afxdialogex.h"


// CPUPage dialog

class CPUPage : public CDialogEx
{
	DECLARE_DYNAMIC(CPUPage)

public:
	CPUPage(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CPUPage();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CPU_INFO_DIALOG };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
public:
	CEdit m_fabricante;
	CEdit m_arquitetura;
	CEdit m_socket;
	CEdit m_cores;
	CEdit m_threads;
	CEdit m_l1;
	CEdit m_l2;
	CEdit m_l3;
	CEdit m_l4;
	CEdit m_modelo;
	virtual BOOL OnInitDialog();
private:
	void LoadManufacturerLogo();
	void LoadCPUData();
public:
	CStatic m_logoPlaceholder;
	CImage m_manufacturerLogo;
	afx_msg void OnPaint();
};
