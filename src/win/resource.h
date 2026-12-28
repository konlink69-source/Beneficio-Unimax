// Identificadores de recursos (ventanas, controles y menús).
#pragma once

#ifndef IDC_STATIC
#define IDC_STATIC (-1)
#endif

#define IDI_APP 1
#define IDR_MENU 100

// ---------------------------------------------------------------- Plantillas de diálogo
#define IDD_PAG_FACTURA 200
#define IDD_PAG_FACTURAS 201
#define IDD_PAG_CLIENTES 202
#define IDD_PAG_PRECIOS 203
#define IDD_PAG_DEUDAS 204
#define IDD_PAG_CAJA 205
#define IDD_PAG_VENTAS 206
#define IDD_PAG_REPORTES 207
#define IDD_PAG_CONFIG 208
#define IDD_PAG_INICIO 209

#define IDD_SEL_CLIENTE 220
#define IDD_NUEVA_DEUDA 221
#define IDD_DETALLE_DEUDA 222
#define IDD_ABONO 223
#define IDD_MOVIMIENTO 224
#define IDD_TEXTO 225
#define IDD_RECORDATORIO 226
#define IDD_INGRESO 227
#define IDD_CAMBIAR_CLAVE 228
#define IDD_CODIGO 229
#define IDD_AUTORIZAR 230
#define IDD_USUARIOS 231
#define IDD_USUARIO 232
#define IDD_PROGRESO 233
#define IDD_NUBE 234
#define IDD_RESPALDOS_NUBE 235
#define IDD_ACTUALIZACION 236
#define IDD_CLIENTE_NUEVO 237
#define IDD_APERTURA 238
#define IDD_PAG_DEPOSITOS 239
#define IDD_LIQUIDAR 240
#define IDD_PAG_BITACORA 241
#define IDD_PAG_TRABAJADORES 242
#define IDD_TRABAJADOR 243
#define IDD_PAGO_TRABAJADOR 244
#define IDD_ANTICIPO 245
#define IDD_TRASPASO 246
#define IDD_PAG_RESUMEN 247
#define IDD_MOVIL 248

// ---------------------------------------------------------------- Menú
#define IDM_RESPALDAR 40001
#define IDM_CARPETA 40002
#define IDM_SALIR 40003
#define IDM_ACERCA 40005
#define IDM_PLANTILLAS 40006
#define IDM_INSTALAR 40007
#define IDM_CAMBIAR_CLAVE 40008
#define IDM_USUARIOS 40009
#define IDM_CERRAR_SESION 40010
#define IDM_NUBE_SINCRONIZAR 40012
#define IDM_NUBE_RESPALDOS 40013
#define IDM_NUBE_CONFIGURAR 40014
#define IDM_ACTUALIZAR 40015
#define IDM_MOVIL 40030
#define IDM_PRACTICA 40016

// ---------------------------------------------------------------- Plantillas de Excel incluidas en el .exe
#define IDR_PLT_FACTURA 300
#define IDR_PLT_CIERRE_CAJA 301
#define IDR_PLT_ESTADO_CUENTA 302
#define IDR_PLT_DEUDAS 303
#define IDR_PLT_COMPRAS 304
#define IDR_PLT_VENTAS 305
#define IDR_PLT_CAJA 306
#define IDR_PLT_GENERAL 307
#define IDR_PLT_MOVIMIENTOS 308
#define IDR_PLT_TRABAJADORES 309

// Logo para el encabezado de la ventana, logo del comprobante y marcas de agua
#define IDB_LOGO 310
#define IDB_LOGO_DOC 311
#define IDB_MARCA1 312
#define IDB_MARCA2 313
#define IDR_MOVIL_HTML 310
#define IDR_MARCA_PNG1 320
#define IDR_MARCA_PNG2 321

// ---------------------------------------------------------------- Comprobante de compra
#define IDC_F_DNI 1001
#define IDC_F_BUSCAR 1002
#define IDC_F_NOMBRE 1003
#define IDC_F_TELEFONO 1004
#define IDC_F_INFO 1005
#define IDC_F_NUMERO 1006
#define IDC_F_FECHA 1007
#define IDC_F_PRECIOS 1008
#define IDC_F_TIPO 1009
#define IDC_F_CANTIDAD 1010
#define IDC_F_UNIDAD 1011
#define IDC_F_PRECIO 1013
#define IDC_F_SUBTOTAL 1014
#define IDC_F_AGREGAR 1015
#define IDC_F_QUITAR 1016
#define IDC_F_LINEAS 1017
#define IDC_F_TOTAL 1018
#define IDC_F_PAGADO 1019
#define IDC_F_SALDO 1020
#define IDC_F_VENCE 1021
#define IDC_F_OBS 1022
#define IDC_F_GUARDAR_IMP 1023
#define IDC_F_GUARDAR 1024
#define IDC_F_LIMPIAR 1025
#define IDC_F_PESO_INFO 1026
#define IDC_F_LBL_DNI 1030
#define IDC_F_LBL_NOMBRE 1031
#define IDC_F_LBL_TEL 1032
#define IDC_F_BUSCA 1034
#define IDC_F_CLI_NOMBRE 1035
#define IDC_F_CLI_DATOS 1036
#define IDC_F_CLI_DEUDA 1037
#define IDC_F_CLI_QUITAR 1038
#define IDC_F_SACOS 1039
#define IDC_F_TARA 1040
#define IDC_F_ANTERIOR 1041
#define IDC_F_DESCUENTO 1042
#define IDC_F_LBL_TARA 1043
#define IDC_F_LBL_PRECIO 1044

// ---------------------------------------------------------------- Historial
#define IDC_H_DESDE 1101
#define IDC_H_HASTA 1102
#define IDC_H_FILTRO 1103
#define IDC_H_BUSCAR 1104
#define IDC_H_LISTA 1105
#define IDC_H_IMPRIMIR 1106
#define IDC_H_ANULAR 1107
#define IDC_H_RESUMEN 1108
#define IDC_H_HOY 1109
#define IDC_H_MES 1110
#define IDC_H_CLIENTES 1111
#define IDC_H_VER 1112
#define IDC_H_CARPETA 1113
#define IDC_H_EXCEL 1114
#define IDC_H_PERIODO 1115
#define IDC_H_LBL_A 1116
#define IDC_H_BORRAR 1117

// ---------------------------------------------------------------- Clientes
#define IDC_C_NOMBRE 1201
#define IDC_C_DNI 1202
#define IDC_C_TELEFONO 1203
#define IDC_C_DIRECCION 1204
#define IDC_C_TIPO 1205
#define IDC_C_NUEVO 1206
#define IDC_C_GUARDAR 1207
#define IDC_C_ELIMINAR 1208
#define IDC_C_ESTADO 1209
#define IDC_C_BUSCAR 1210
#define IDC_C_LISTA 1211
#define IDC_C_RESUMEN 1212
#define IDC_C_MODO 1213
#define IDC_C_RTN 1214
#define IDC_C_CARNET 1215
#define IDC_C_BUSCAR_LBL 1216

// ---------------------------------------------------------------- Precios
#define IDC_P_FECHA 1301
#define IDC_P_GUARDAR 1302
#define IDC_P_ESTADO 1303
#define IDC_P_LISTA 1304
#define IDC_P_LB1 1311
#define IDC_P_LB2 1312
#define IDC_P_LB3 1313
#define IDC_P_QQ1 1321
#define IDC_P_QQ2 1322
#define IDC_P_QQ3 1323

// ---------------------------------------------------------------- Deudas
#define IDC_D_TIPO 1401
#define IDC_D_ESTADO 1402
#define IDC_D_FILTRO 1403
#define IDC_D_BUSCAR 1404
#define IDC_D_NUEVA 1405
#define IDC_D_ABONO 1406
#define IDC_D_DETALLE 1407
#define IDC_D_ANULAR 1408
#define IDC_D_RECORDATORIO 1409
#define IDC_D_REPORTE 1410
#define IDC_D_RESUMEN 1411
#define IDC_D_LISTA 1412
#define IDC_D_CUENTA 1413

// ---------------------------------------------------------------- Caja
#define IDC_K_FECHA 1501
#define IDC_K_ESTADO 1502
#define IDC_K_MOV 1503
#define IDC_K_ELIMINAR 1504
#define IDC_K_REPORTE 1505
#define IDC_K_INICIAL 1506
#define IDC_K_INGRESOS 1507
#define IDC_K_EGRESOS 1508
#define IDC_K_ESPERADO 1509
#define IDC_K_CONTADO 1510
#define IDC_K_DIFERENCIA 1511
#define IDC_K_NOTAS 1512
#define IDC_K_CERRAR 1513
#define IDC_K_REABRIR 1514
#define IDC_K_AVISO 1515
#define IDC_K_LISTA 1516
#define IDC_K_HOY 1517
#define IDC_K_ANTERIOR 1518
#define IDC_K_APERTURA 1519
#define IDC_K_ABRIR 1520
#define IDC_K_APERTURA_INFO 1521
#define IDC_K_CUENTAS 1522
#define IDC_K_CAJA 1523
#define IDC_K_TRASPASO 1524

// ---------------------------------------------------------------- Ventas
#define IDC_V_DNI 1601
#define IDC_V_BUSCAR 1602
#define IDC_V_NOMBRE 1603
#define IDC_V_FECHA 1604
#define IDC_V_TIPO 1605
#define IDC_V_CANTIDAD 1606
#define IDC_V_UNIDAD 1607
#define IDC_V_PRECIO 1608
#define IDC_V_TOTAL 1609
#define IDC_V_RECIBIDO 1610
#define IDC_V_VENCE 1611
#define IDC_V_OBS 1612
#define IDC_V_GUARDAR 1613
#define IDC_V_LIMPIAR 1614
#define IDC_V_DESDE 1615
#define IDC_V_HASTA 1616
#define IDC_V_LISTAR 1617
#define IDC_V_ANULAR 1618
#define IDC_V_RESUMEN 1619
#define IDC_V_LISTA 1620
#define IDC_V_NUMERO 1621
#define IDC_V_INFO 1622
#define IDC_V_BUSCA 1623
#define IDC_V_CLI_NOMBRE 1624
#define IDC_V_CLI_DATOS 1625
#define IDC_V_CLI_DEUDA 1626
#define IDC_V_CLI_CAMBIAR 1627
#define IDC_V_PERIODO 1628
#define IDC_V_LBL_A 1629
#define IDC_V_RECIBO 1630
#define IDC_V_LBL_PRECIO 1631

// ---------------------------------------------------------------- Reportes
#define IDC_R_DESDE 1701
#define IDC_R_HASTA 1702
#define IDC_R_HOY 1703
#define IDC_R_MES 1704
#define IDC_R_COMPRAS 1705
#define IDC_R_VENTAS 1706
#define IDC_R_CAJA 1707
#define IDC_R_DEUDAS 1708
#define IDC_R_ESTADO 1709
#define IDC_R_CARPETA 1710
#define IDC_R_CIERRE 1711
#define IDC_R_MESANT 1712
#define IDC_R_INFO 1713
#define IDC_R_INFORME 1714
#define IDC_R_GENERAL 1715
#define IDC_R_PERIODO 1716
#define IDC_R_LBL_A 1717
#define IDC_R_INVENTARIO 1718
#define IDC_R_CUENTA 1719
#define IDC_R_CAJA_SEL 1720
#define IDC_R_MOVS 1721
#define IDC_R_TIPO_MOV 1722
#define IDC_R_ORIGEN 1723

// ---------------------------------------------------------------- Configuración
#define IDC_G_EMPRESA 1801
#define IDC_G_RTN 1802
#define IDC_G_DIRECCION 1803
#define IDC_G_TELEFONO 1804
#define IDC_G_APERTURA 1805
#define IDC_G_NUMFAC 1806
#define IDC_G_NUMVEN 1807
#define IDC_G_PDF 1808
#define IDC_G_DIAS 1809
#define IDC_G_ALABRIR 1810
#define IDC_G_HORA 1811
#define IDC_G_ACTIVAR 1812
#define IDC_G_DESACTIVAR 1813
#define IDC_G_AVISO_ESTADO 1814
#define IDC_G_RUTA 1815
#define IDC_G_RESPALDAR 1816
#define IDC_G_CARPETA 1817
#define IDC_G_GUARDAR 1818
#define IDC_G_PROBAR 1819
#define IDC_G_IMPRESORA 1820
#define IDC_G_COPIAS 1821
#define IDC_G_PDF_COMP 1822
#define IDC_G_MARCA 1823
#define IDC_G_USUARIOS 1824
#define IDC_G_CLAVE 1825
#define IDC_G_PROBAR_IMP 1826
#define IDC_G_MINIMO 1827
#define IDC_G_NUMFAC_P 1829
#define IDC_G_NUBE 1830
#define IDC_G_PESO_SACO 1831
#define IDC_G_DESC_HUMEDO 1832
#define IDC_G_DESC_SECO 1833

// ---------------------------------------------------------------- Diálogos
#define IDC_S_BUSCAR 2001
#define IDC_S_LISTA 2002

#define IDC_N_DNI 2101
#define IDC_N_BUSCAR 2102
#define IDC_N_NOMBRE 2103
#define IDC_N_INFO 2104
#define IDC_N_PORCOBRAR 2105
#define IDC_N_PORPAGAR 2106
#define IDC_N_ORIGEN 2107
#define IDC_N_MONTO 2108
#define IDC_N_FECHA 2109
#define IDC_N_VENCE 2110
#define IDC_N_CONCEPTO 2111
#define IDC_N_CAJA 2112
#define IDC_N_CAJA_INFO 2113
#define IDC_N_BUSCA 2114
#define IDC_N_CLI_NOMBRE 2115
#define IDC_N_CLI_DEUDA 2116
#define IDC_N_CLI_CAMBIAR 2117
#define IDC_N_CUENTA 2118

#define IDC_DD_INFO 2201
#define IDC_DD_LISTA 2202
#define IDC_DD_ABONAR 2203
#define IDC_DD_ANULAR 2204

#define IDC_A_INFO 2301
#define IDC_A_MONTO 2302
#define IDC_A_TODO 2303
#define IDC_A_FECHA 2304
#define IDC_A_NOTA 2305
#define IDC_A_CAJA 2306

#define IDC_M_INGRESO 2401
#define IDC_M_EGRESO 2402
#define IDC_M_MONTO 2403
#define IDC_M_CONCEPTO 2404
#define IDC_M_INFO 2405

#define IDC_T_PROMPT 2501
#define IDC_T_TEXTO 2502

#define IDC_RC_RESUMEN 2601
#define IDC_RC_LISTA 2602
#define IDC_RC_IR 2603
#define IDC_RC_EXCEL 2604

#define IDC_L_LOGO 2701
#define IDC_L_TITULO 2702
#define IDC_L_USUARIO 2703
#define IDC_L_CLAVE 2704
#define IDC_L_INFO 2705
#define IDC_L_AYUDA 2706
#define IDC_L_OLVIDO 2707
#define IDC_L_TARJETAS 2708
#define IDC_L_USUARIO_LBL 2709

#define IDC_K2_INFO 2801
#define IDC_K2_ACTUAL 2802
#define IDC_K2_ACTUAL_LBL 2803
#define IDC_K2_NUEVA 2804
#define IDC_K2_REPETIR 2805

#define IDC_C2_CODIGO 2901

#define IDC_A2_INFO 3101
#define IDC_A2_USUARIO 3102
#define IDC_A2_CLAVE 3103

#define IDC_U_LISTA 3201
#define IDC_U_NUEVO 3202
#define IDC_U_EDITAR 3203
#define IDC_U_CLAVE 3204
#define IDC_U_CODIGO 3205

#define IDC_U2_USUARIO 3301
#define IDC_U2_NOMBRE 3302
#define IDC_U2_ROL 3303
#define IDC_U2_CLAVE 3304
#define IDC_U2_REPETIR 3305
#define IDC_U2_CLAVE_LBL 3306
#define IDC_U2_REPETIR_LBL 3307
#define IDC_U2_ACTIVO 3308
#define IDC_U2_CAMBIAR 3309

#define IDC_P_TEXTO 3401
#define IDC_P_BARRA 3402

#define IDC_N_ESTADO 3501
#define IDC_N_CONECTAR 3502
#define IDC_N_SINCRONIZAR 3503
#define IDC_N_RESPALDOS 3504
#define IDC_N_CLIENTE 3505
#define IDC_N_SECRETO 3506
#define IDC_N_GUARDAR 3507
#define IDC_N_AVANZADO 3508
#define IDC_N_AV1 3509
#define IDC_N_AV2 3510
#define IDC_N_AV3 3511
#define IDC_N_AV4 3512

#define IDC_RN_LISTA 3601
#define IDC_RN_RESTAURAR 3602
#define IDC_RN_DESCARGAR 3603
#define IDC_RN_INFO 3604

#define IDC_AC_INFO 3701
#define IDC_AC_NOTAS 3702

#define IDC_CN_NOMBRE 3801
#define IDC_CN_DNI 3802
#define IDC_CN_TEL 3803
#define IDC_CN_RTN 3804
#define IDC_CN_CARNET 3805
#define IDC_CN_DIR 3806
#define IDC_CN_INFO 3807

#define IDC_AP_INFO 3901
#define IDC_AP_MONTO 3902
#define IDC_AP_DIFERENCIA 3903

// Depósitos
#define IDC_DP_BUSCA 4001
#define IDC_DP_CLI_NOMBRE 4002
#define IDC_DP_CLI_DATOS 4003
#define IDC_DP_CLI_DEUDA 4004
#define IDC_DP_CLI_CAMBIAR 4005
#define IDC_DP_NUMERO 4006
#define IDC_DP_FECHA 4007
#define IDC_DP_TIPO 4008
#define IDC_DP_CANTIDAD 4009
#define IDC_DP_UNIDAD 4010
#define IDC_DP_SACOS 4011
#define IDC_DP_TARA 4012
#define IDC_DP_PESO_INFO 4013
#define IDC_DP_OBS 4014
#define IDC_DP_GUARDAR 4015
#define IDC_DP_LIMPIAR 4016
#define IDC_DP_FILTRO 4017
#define IDC_DP_VENDER 4018
#define IDC_DP_VER 4019
#define IDC_DP_ANULAR 4020
#define IDC_DP_RESUMEN 4021
#define IDC_DP_LISTA 4022
#define IDC_DP_LBL_TARA 4023

// Venta de café en depósito
#define IDC_LQ_INFO 4101
#define IDC_LQ_CANTIDAD 4102
#define IDC_LQ_UNIDAD 4103
#define IDC_LQ_TODO 4104
#define IDC_LQ_PRECIO 4105
#define IDC_LQ_PRECIO_INFO 4106
#define IDC_LQ_FECHA 4107
#define IDC_LQ_TOTAL 4108
#define IDC_LQ_PAGADO 4109
#define IDC_LQ_VENCE 4110
#define IDC_LQ_OBS 4111
#define IDC_LQ_CAJA 4112
#define IDC_LQ_DESCUENTO 4113
#define IDC_LQ_DESC_INFO 4114
#define IDC_LQ_LBL_PRECIO 4115

// Bitácora
#define IDC_B_PERIODO 4201
#define IDC_B_DESDE 4202
#define IDC_B_A 4203
#define IDC_B_HASTA 4204
#define IDC_B_USUARIO 4205
#define IDC_B_TIPO 4206
#define IDC_B_FILTRO 4207
#define IDC_B_RESUMEN 4208
#define IDC_B_LISTA 4209
#define IDC_B_DETALLE_LBL 4210
#define IDC_B_DETALLE 4211

// Trabajadores (pestaña)
#define IDC_W_LISTA 4301
#define IDC_W_NUEVO 4302
#define IDC_W_EDITAR 4303
#define IDC_W_ACTIVAR 4304
#define IDC_W_INACTIVOS 4305
#define IDC_W_NOMBRE 4306
#define IDC_W_RESUMEN 4307
#define IDC_W_PAGAR 4308
#define IDC_W_ANTICIPO 4309
#define IDC_W_PERIODO 4310
#define IDC_W_DESDE 4311
#define IDC_W_A 4312
#define IDC_W_HASTA 4313
#define IDC_W_SOLO 4314
#define IDC_W_VER 4315
#define IDC_W_ANULAR 4316
#define IDC_W_REPORTE 4317
#define IDC_W_HIST 4318
#define IDC_W_TOTALES 4319

// Datos del trabajador
#define IDC_TJ_NOMBRE 4401
#define IDC_TJ_IDENTIDAD 4402
#define IDC_TJ_TELEFONO 4403
#define IDC_TJ_CARGO 4404
#define IDC_TJ_DIA 4405
#define IDC_TJ_HORA 4406
#define IDC_TJ_ACTIVO 4407

// Pago a trabajador
#define IDC_PT_TRAB 4501
#define IDC_PT_FECHA 4502
#define IDC_PT_DIA 4503
#define IDC_PT_HORA 4504
#define IDC_PT_DESDE 4505
#define IDC_PT_HASTA 4506
#define IDC_PT_LBL_CANT 4507
#define IDC_PT_CANTIDAD 4508
#define IDC_PT_TARIFA 4509
#define IDC_PT_ANTICIPOS 4510
#define IDC_PT_CALCULO 4511
#define IDC_PT_OBS 4512
#define IDC_PT_CAJA 4513

// Anticipo a trabajador
#define IDC_AT_TRAB 4601
#define IDC_AT_FECHA 4602
#define IDC_AT_MONTO 4603
#define IDC_AT_OBS 4604
#define IDC_AT_INFO 4605

// Traspaso entre cajas
#define IDC_TR_INFO 4701
#define IDC_TR_DE_CAFE 4702
#define IDC_TR_DE_OPER 4703
#define IDC_TR_SALDOS 4704
#define IDC_TR_MONTO 4705
#define IDC_TR_CONCEPTO 4706

// Pestaña Resumen diario
#define IDC_RD_PERIODO 4801
#define IDC_RD_DESDE 4802
#define IDC_RD_A 4803
#define IDC_RD_HASTA 4804
#define IDC_RD_LISTA 4805
#define IDC_RD_TODOS 4806
#define IDC_RD_NINGUNO 4807
#define IDC_RD_INFORME 4808
#define IDC_RD_TITULO 4809
#define IDC_RD_UVA 4810
#define IDC_RD_UVA_L 4811
#define IDC_RD_HUM 4812
#define IDC_RD_HUM_L 4813
#define IDC_RD_SECO 4814
#define IDC_RD_SECO_L 4815
#define IDC_RD_PERG 4816
#define IDC_RD_PERG_L 4817
#define IDC_RD_TOTAL 4818
#define IDC_RD_COMPR 4819
#define IDC_RD_NOTA 4820

// Ventana Teléfonos
#define IDC_MV_ACTIVO 4901
#define IDC_MV_PUERTO 4902
#define IDC_MV_DIRECCION 4903
#define IDC_MV_ESTADO 4904
#define IDC_MV_PASOS 4905
#define IDC_MV_FIREWALL 4906
#define IDC_MV_ABRIR 4907

// Control de pestañas de la ventana principal.
#define IDC_PESTANAS 3000
