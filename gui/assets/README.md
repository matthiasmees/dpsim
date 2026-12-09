# DPsim IEC-inspired SVG symbols — v2.1

Ten component types have horizontal and vertical **connection** variants (20 SVG files). The DC voltage and current sources add four domain-specific variants. The original component symbols use a 100×100 viewBox. PiLine uses a 100×20 horizontal viewBox and a 20×100 vertical viewBox. The artwork is black monochrome geometry suitable for Qt-side recoloring.

- `*_horizontal.svg`: electrical terminals at `(0,50)` and `(100,50)`.
- `*_vertical.svg`: electrical terminals at `(50,0)` and `(50,100)`.
- PiLine: horizontal terminals at `(0,10)` and `(100,10)`; vertical terminals at `(10,0)` and `(10,100)`. The SVG's long axis is the terminal axis; preserve its non-square aspect ratio.
- Converter: `~` on AC side and DC marking (solid line over dashed line) on DC side. AC left / DC right when horizontal; AC top / DC bottom when vertical. The markings remain upright in both.
- AC source: sine waveform remains upright in both variants.
- DC voltage source: polarity marks remain upright in both variants.
- DC current source: arrow follows the terminal direction.
- Busbar: exceptional equipotential component. Horizontal *connection direction* means a vertical bar (long broad edges at x=46 and x=54); vertical direction means a horizontal bar (long broad edges at y=46 and y=54). First snap anchor is at the midpoint of whichever broad edge the user selects; `default_anchor` is provided for implementations with only one initial snap target. Afterward, arbitrary points along those broad edges are available for multiple connections. Never snap to short tips.

SVGs only draw symbols: port locations, terminal roles and busbar snapping policy are authoritative in `symbols.json`. The GUI must represent topology and theme recoloring independently. IEC-inspired examples, not certified IEC 60617 artwork.
