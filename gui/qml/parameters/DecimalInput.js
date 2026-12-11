function parse(value) {
    var text = String(value).trim();
    if (!text || (text.indexOf(",") >= 0 && text.indexOf(".") >= 0))
        return NaN;
    if (text.indexOf(",") >= 0) {
        if (text.indexOf(",") !== text.lastIndexOf(","))
            return NaN;
        text = text.replace(",", ".");
    }
    return Number(text);
}
