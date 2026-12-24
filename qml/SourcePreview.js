.pragma library

function suffix(name) {
    var dot = name.lastIndexOf(".");
    return dot < 0 ? "" : name.slice(dot + 1).toLowerCase();
}

function languageFor(name) {
    var type = suffix(name);
    if (/^(txt|log|csv|tsv)$/.test(type)) return "";
    if (/^(py|pyw)$/.test(type)) return "python";
    if (/^(tex|sty|cls|bib)$/.test(type)) return "latex";
    if (/^(md|markdown)$/.test(type)) return "markdown";
    if (/^(rst|adoc)$/.test(type)) return "markup";
    if (/^(json|jsonl)$/.test(type)) return "json";
    if (/^(yaml|yml|toml|ini|cfg|conf|sh|bash|zsh|fish|rb|r)$/.test(type)) return "hash";
    if (/^(xml|svg|html|htm)$/.test(type)) return "tags";
    return type ? "source" : "";
}

function invalidJson(name, contents) {
    var type = suffix(name);
    if (type !== "json" && type !== "jsonl") return false;
    try {
        if (type === "json") JSON.parse(contents);
        else contents.split("\n").forEach(function(line) {
            if (line.trim() !== "") JSON.parse(line);
        });
        return false;
    } catch (error) {
        return true;
    }
}

function escapeText(text) {
    return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
               .replace(/\t/g, "    ")
               .replace(/ {2,}/g, function(spaces) {
                   return spaces.replace(/  /g, "&nbsp; ");
               });
}

// Photos and links in untrusted Markdown are displayed as text, with no external resources.
function markdownInline(line) {
    if (line.length > 4096) return escapeText(line);
    var tokens = /`([^`]+)`|\*\*([^*]+)\*\*|__([^_]+)__|\*([^*]+)\*|\b_([^_]+)_(?!\w)|!?\[([^\]]+)\]\([^)]+\)/g;
    var result = "";
    var last = 0;
    var token;
    while ((token = tokens.exec(line))) {
        result += escapeText(line.slice(last, token.index));
        if (token[1]) result += "<code>" + escapeText(token[1]) + "</code>";
        else if (token[2] || token[3]) result += "<b>" + escapeText(token[2] || token[3]) + "</b>";
        else if (token[4] || token[5]) result += "<i>" + escapeText(token[4] || token[5]) + "</i>";
        else result += escapeText(token[6]);
        last = tokens.lastIndex;
    }
    return result + escapeText(line.slice(last));
}

function renderMarkdown(contents) {
    var html = [];
    var paragraph = [];
    var list = "";
    var fence = "";

    function finishParagraph() {
        if (paragraph.length) html.push("<p>" + paragraph.join(" ") + "</p>");
        paragraph = [];
    }

    function finishList() {
        if (list) html.push("</" + list + ">");
        list = "";
    }

    contents.replace(/\r\n?/g, "\n").split("\n").forEach(function(line) {
        var marker = /^ {0,3}(`{3,}|~{3,})(.*)$/.exec(line);
        if (fence) {
            if (marker && marker[1][0] === fence[0] && marker[1].length >= fence.length && !marker[2].trim()) {
                html.push("</pre>");
                fence = "";
            } else html.push(escapeText(line) + "\n");
            return;
        }
        var item = /^ {0,3}([-+*]|\d{1,9}[.)])[ \t]+(.+)$/.exec(line);
        if (item) {
            finishParagraph();
            var type = /^\d/.test(item[1]) ? "ol" : "ul";
            if (list !== type) {
                finishList();
                list = type;
                html.push("<" + list + ">");
            }
            html.push("<li>" + markdownInline(item[2]) + "</li>");
            return;
        }
        finishList();
        var heading = /^ {0,3}(#{1,6})[ \t]+(.+)$/.exec(line);
        var quote = /^ {0,3}>[ \t]?(.*)$/.exec(line);
        var underline = /^ {0,3}(=+|-+)[ \t]*$/.exec(line);
        if (underline && paragraph.length === 1) {
            var level = underline[1][0] === "=" ? "h1" : "h2";
            html.push("<" + level + ">" + paragraph.pop() + "</" + level + ">");
        } else if (marker || heading || quote || !line.trim()) {
            finishParagraph();
            if (marker) {
                fence = marker[1];
                html.push("<pre>");
            } else if (heading) {
                var tag = "h" + heading[1].length;
                html.push("<" + tag + ">" + markdownInline(heading[2].replace(/[ \t]+#+[ \t]*$/, "")) + "</" + tag + ">");
            } else if (quote) html.push("<blockquote>" + markdownInline(quote[1]) + "</blockquote>");
        } else {
            paragraph.push(markdownInline(line.trim()) + (/ {2,}$/.test(line) ? "<br/>" : ""));
        }
    });
    finishList();
    finishParagraph();
    if (fence) html.push("</pre>");
    return html.join("");
}

function highlight(contents, language, colors) {
    var pattern;
    if (language === "latex") pattern = /%.*$|\\(?:[A-Za-z@]+|[^\s])|[{}$]/g;
    else if (language === "markup") pattern = /^\s{0,3}#{1,6}\s.*$|^\s*~~~.*$|^\s*```.*$|`[^`]+`|\*\*[^*]+\*\*|\[[^\]]+\]\([^)]+\)/g;
    else if (language === "tags") pattern = /<!--.*?-->|<\/?[A-Za-z][^>]*>|&[A-Za-z]+;/g;
    else if (language === "python" || language === "hash")
        pattern = /#[^\n]*$|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\b(?:0[xX][\da-fA-F]+|\d+(?:\.\d+)?)\b|\b(?:and|as|assert|async|await|break|class|continue|def|del|elif|else|except|False|finally|for|from|if|import|in|is|lambda|None|not|or|pass|raise|return|True|try|while|with|yield)\b/g;
    else if (language === "json")
        pattern = /"(?:\\.|[^"\\])*"|\b(?:true|false|null)\b|-?\b\d+(?:\.\d+)?(?:[Ee][+-]?\d+)?/g;
    else
        pattern = /\/\/.*$|\/\*.*?\*\/|--\s.*$|#[A-Za-z]+|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|`(?:\\.|[^`\\])*`|\b(?:0[xX][\da-fA-F]+|\d+(?:\.\d+)?)\b|\b(?:break|case|class|const|continue|default|def|delete|else|enum|export|false|for|function|if|import|let|null|package|public|return|select|struct|switch|throw|true|typedef|var|void|while)\b/gi;

    var lines = contents.split("\n");
    for (var i = 0; i < lines.length; ++i) {
        var last = 0;
        var line = lines[i].replace(/\r$/, "");
        if (line.length > 4096) {
            lines[i] = escapeText(line);
            continue;
        }
        var output = "";
        var token;
        pattern.lastIndex = 0;
        while ((token = pattern.exec(line))) {
            var word = token[0];
            var isComment = /^(\/\/|\/\*|<!--|--\s)/.test(word) ||
                ((language === "python" || language === "hash") && word[0] === "#") ||
                (language === "latex" && word[0] === "%");
            var color = isComment ? colors.comment : /^[\"'`]/.test(word) ?
                        colors.string : /^-?\d/.test(word) ? colors.number : colors.keyword;
            output += escapeText(line.slice(last, token.index)) +
                      '<span style="color:' + color + '">' + escapeText(word) + '</span>';
            last = pattern.lastIndex;
        }
        lines[i] = output + escapeText(line.slice(last));
    }
    return "<div>" + lines.join("<br/>") + "</div>";
}
