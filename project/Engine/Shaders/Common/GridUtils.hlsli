// 画面上でthicknessピクセルの太さの線を引き、線の上で0、線から離れると1を返す
float GridLine(float2 uv, float scale, float thickness)
{
    float2 grid = abs(frac(uv * scale - 0.5) - 0.5) / fwidth(uv * scale);
    float line1 = min(grid.x, grid.y);
    return smoothstep(0.0, thickness, line1);
}

float3 DrawArtGridColor(float2 uvCoords, float2 resolution)
{
    float2 uv = uvCoords - 0.5;

    // グリッドの1マスが1になる大きさへ広げる
    uv *= 10000.0;

    // 細い線
    float scale = 1.0;
    float thickness = 1.5;

    float normalLine = GridLine(uv, scale, thickness);
    float gridMask = 1.0 - normalLine;

    // 10マスごとの太い線
    float majorLineThickness = 1.5;
    float majorInterval = 10.0;

    float2 majorUV = uv / majorInterval;
    float majorLine = GridLine(majorUV, 1.0, majorLineThickness);
    float majorMask = 1.0 - majorLine;

    float3 backgroundColor = float3(0.05, 0.05, 0.05);
    float3 lineColor = float3(0.07, 0.07, 0.07);
    float3 majorLineColor = float3(0.20, 0.20, 0.20);

    // 太い線を上に重ねる
    float3 color = lerp(backgroundColor, lineColor, gridMask);
    color = lerp(color, majorLineColor, majorMask);

    float axisThickness = 2.0;

    // 縦の中心線は緑で、Z軸を表す
    float zAxis =
        smoothstep(0.0, 1.0,
            abs(uv.x) / (fwidth(uv.x) * axisThickness));
    color = lerp(color, float3(0.1, 0.6, 0.1), 1.0 - zAxis);

    // 横の中心線は赤で、X軸を表す
    float xAxis =
        smoothstep(0.0, 1.0,
            abs(uv.y) / (fwidth(uv.y) * axisThickness));
    color = lerp(color, float3(0.6, 0.1, 0.1), 1.0 - xAxis);

    return color;
}

// 線の無いマスの中は捨てて、下が透けて見えるようにする
bool ShouldDiscardArtGrid(float2 uvCoords)
{
    float2 uv = (uvCoords - 0.5f) * 10000.0;
    float zAxis = smoothstep(0.0, 1.0, abs(uv.x) / (fwidth(uv.x) * 2.0));
    float xAxis = smoothstep(0.0, 1.0, abs(uv.y) / (fwidth(uv.y) * 2.0));

    float normalLine = GridLine(uv, 1.0, 2.0);
    float gridMask = 1.0 - normalLine;

    float majorLine = GridLine(uv / 10.0, 1.0, 2.0);
    float majorMask = 1.0 - majorLine;

    float gridAlpha = max(gridMask, majorMask);
    gridAlpha = max(gridAlpha, 1.0 - zAxis);
    gridAlpha = max(gridAlpha, 1.0 - xAxis);

    return gridAlpha < 1e-8;
}
