-- apariencia
vim.opt.termguicolors = true
vim.opt.background = "dark"
vim.opt.number = true
vim.cmd.colorscheme("vim")
-- colores
local hi = vim.api.nvim_set_hl

hi(0, "Comment", { fg = "#89939E" })
hi(0, "Identifier", { fg = "#A3B8D0" })
hi(0, "PreProc", { fg = "#BBA8D1" })
hi(0, "Constant", { fg = "#E0A0A0" })
hi(0, "String", { fg = "#A8C49A" })
hi(0, "Statement", { fg = "#D4BC91" })
hi(0, "Type", { fg = "#A3B8D0" })
hi(0, "Special", { fg = "#BBA8D1" })
--interfaz
hi(0, "Directory", { fg = "#A3B8D0" })
hi(0, "Title", { fg = "#B8B8B8" })
hi(0, "LineNr", { fg = "#89939E" })
hi(0, "CursorLineNr", { fg = "#D4D4D4" })
hi(0, "CursorLine", { bg = "#303030" })
hi(0, "Visual", { bg = "#404040" })
hi(0, "NonText", { fg = "#505050" })
hi(0, "WinSeparator", { fg = "#404040" })
hi(0, "MatchParen", { bg = "#404040", bold = true })

-- sangría
vim.opt.expandtab = true
vim.opt.tabstop = 2
vim.opt.shiftwidth = 2
-- resaltado de sintaxis
vim.cmd("syntax enable")
vim.cmd("filetype plugin indent on")

-- desactivor el explorador predeterminado
vim.g.loaded_netrw = 1
vim.g.loaded_netrwPlugin = 1
-- explorador de archivos
require("nvim-tree").setup({
  view = {
    width = 28,
  },
  renderer = {
    indent_markers = {
      enable = true,
    },
  },
})
-- barra de archivos abiertos
require("bufferline").setup({
  highlights = {
    fill = { bg = "#191919" },
    background = { fg = "#999999", bg = "#191919" },
    buffer_visible = { fg = "#B8B8B8", bg = "#191919" },
    buffer_selected = {
        fg = "#D4D4D4",
        bg = "#303030",
        bold = true,
        italic = false,
    },
    indicator_selected = { fg = "#A3B8D0", bg = "#303030" },
    separator = { fg = "#191919", bg = "#191919" },
    separator_selected = { fg = "#191919", bg = "#303030" },
    close_button = { fg = "#999999", bg = "#191919" },
    close_button_selected = { fg = "#D4D4D4", bg = "#303030" },
    offset_separator = { fg = "#404040", bg = "#191919" },
  },
  options = {
    mode = "buffers",
    separator_style = "thin",
    show_close_icon = false,
    close_command = "bdelete %d",
    right_mouse_command = "bdelete %d",

    offsets = {
      {
        filetype = "NvimTree",
        highlight = "NvimTreeNormal",
        text = "Archivos",
        text_align = "left",
        separator = true,
      },
    },
  },
})

-- navegar entre archivos abiertos
vim.keymap.set("n", "<A-h>", "<cmd>BufferLineCyclePrev<CR>")
vim.keymap.set("n", "<A-l>", "<cmd>BufferLineCycleNext<CR>")
-- navegar entre vntanas
vim.keymap.set("n", "<C-h>", "<C-w>h")
vim.keymap.set("n", "<C-l>", "<C-w>l")
-- abrir y cerrar el explorador
vim.keymap.set("n", "<C-n>", "<cmd>NvimTreeToggle<CR>")
--abrir terminal
vim.keymap.set("n", "<A-t>", "<cmd>botright 12new | terminal<CR>")
-- modo normal desde la terminal
vim.keymap.set("t", "<Esc><Esc>", "<C-\\><C-n>")
-- navegar verticalmente entre espacios
vim.keymap.set("n", "<C-j>", "<C-w>j")
vim.keymap.set("n", "<C-k>", "<C-w>k")