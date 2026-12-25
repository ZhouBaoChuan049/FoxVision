#pragma once

#include "core/PosterRecord.h"

#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QVector>

namespace wall {

// ============================================================================
// WallLayoutEngine —— 纯几何布局引擎（无 QWidget、无绘制、无场景知识）
//
// 职责：给定卡片数量，产出世界坐标下的卡片矩形集合，并提供一组布局元信息
// （周期尺寸、墙尺寸、通道间距/宽度等）。所有方法都是静态的、确定性的：
//   - 相同的输入 => 相同的布局；
//   - 布局只在 PosterDataModel::generateDemoLibrary() 时生成一次后冻结，
//     相机平移绝不重算，因此卡片坐标在浏览过程中始终稳定。
// 当前采用「巨大海报墙」布局（buildBravais），buildMasonry 为早期瀑布流实现，
// 保留供参考/单测，主链路不再调用。
// ============================================================================
class WallLayoutEngine
{
public:
    // 瀑布流布局配置（仅 buildMasonry 使用）：列宽、列间距、列数、顶部错落、随机种子。
    struct LayoutConfig
    {
        qreal   columnWidth = 226.0;
        qreal   gutter      = 20.0;
        int     columns     = 30;
        qreal   stagger     = 16.0;   // 各列顶部的随机垂直偏移，形成错落边缘
        quint32 seed        = 20261130u;
    };

    // 一张卡片的计算结果：世界坐标左上角、尺寸、形状分类。
    struct Tile
    {
        QPointF   topLeft;
        QSizeF    size;
        CardShape shape = CardShape::Square;
    };

    // 早期瀑布流布局：按列游标把 count 张卡片错落排布（含少量横幅宽卡），
    // 最后整体平移使包围盒中心对齐原点。确定性：相同 config 得相同结果。
    static QVector<Tile> buildMasonry(int count, const LayoutConfig &config);

    // 巨大海报墙布局（主链路使用）：画布由无数面固定尺寸的「巨大海报墙」平铺组成，
    // 每面墙是一个 12x8 块、内含 12 张卡片；卡片用 folia-major 的
    // 4 个 blockTemplates × 4 种镜像（块坐标哈希选模板）决定 cols/rows，
    // 因此是尺寸与长宽比都适中的矩形，不必是正方形。
    // 墙与墙之间留固定间隙，每 2 面墙后的间隙扩成工具栏通道。
    static QVector<Tile> buildBravais(int count);

    // --- 布局元信息 -----------------------------------------------------
    // 下面这组静态查询返回当前闭合进度下的几何参数（随 closure 插值）：
    // 周期尺寸、巨大海报墙尺寸/间隙、工具栏通道间距/宽度/相位。
    // 通道间距是周期宽的整数分之一，保证相机回卷前后工具栏落在同一条通道上。
    static QSizeF bravaisFieldSize();   // 一个平铺周期的总尺寸（相机/场景共用）
    static QSizeF wallSize();           // 单面巨大海报墙的世界尺寸
    static qreal wallGap();             // 墙与墙之间的固定间隙
    static qreal channelSpacing();      // 相邻两条工具栏通道的间距 = 大单元宽
    static qreal channelWidth();        // 布局预留的整条竖直通道宽（闭合时收缩）
    static qreal toolbarWidth();        // 工具栏实际宽度（< channelWidth()）
    static qreal channelInset();        // 工具栏左边缘相对通道起点的内缩量（两侧空隙）
    static qreal firstChannelX();       // 第一条通道的基准 x（closure=0 基准）
    static qreal channelNear(qreal worldX); // 返回离 worldX 最近的一条通道中心 x

    // --- 工具栏通道闭合 ---------------------------------------------------
    // 折叠工具栏后，那条比普通墙间隙更宽的通道收缩成普通墙间隙：两侧巨大
    // 海报墙之间的距离从 channelWidth() 变回 wallGap()，整个周期相应缩短。
    // closure 是全局唯一真源（0=展开 / 1=完全闭合），相机、场景、工具栏与
    // 布局元信息在同一帧读取它，因此合拢动画不会出现两套进度打架或跳帧。
    // buildBravais() 始终按 closure=0 的基准常量生成坐标，闭合只表现为
    // 渲染期的 closureShift()，模型与持久化坐标完全不受影响。
    static void  setChannelClosure(qreal closure); // 设置闭合进度（钳制到 [0,1]）
    static qreal channelClosure();                 // 读取当前闭合进度
    static qreal channelDelta();                   // 通道宽与普通墙间隙之差（182）
    static qreal baseUnitSpan();                   // closure=0 时的大单元宽（3562）
    static qreal closureShift(qreal baseX);        // 基准坐标 x 在渲染期的横向偏移
    static qreal closureMaxShift();                // 当前闭合量下的最大左移量（放宽裁剪矩形用）

    // 按形状与列宽/gutter 计算单张卡片尺寸（buildMasonry 用）。
    static QSizeF sizeForShape(CardShape shape, qreal columnWidth, qreal gutter);

    // 编辑模式网格吸附辅助：把标量/点/矩形吸附到 grid 的整数倍（grid<=0 时原样返回）。
    static qreal  snapValue(qreal value, qreal grid);
    static QPointF snapPoint(const QPointF &point, qreal grid);
    static QRectF  snapRect(const QRectF &rect, qreal grid);
};

} // namespace wall
