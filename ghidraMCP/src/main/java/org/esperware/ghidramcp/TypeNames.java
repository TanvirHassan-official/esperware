package org.esperware.ghidramcp;

import ghidra.app.services.DataTypeQueryService;
import ghidra.program.model.data.CategoryPath;
import ghidra.program.model.data.DataType;
import ghidra.program.model.data.DataTypeManager;
import ghidra.program.model.data.DataTypePath;
import ghidra.program.model.data.FunctionDefinition;
import ghidra.util.task.TaskMonitor;
import java.util.ArrayList;
import java.util.List;

/**
 * Resolves a bare type name when two types share it. A function-pointer typedef also stores its function
 * definition under /functions with the same name; the typedef is the one a caller means.
 */
final class TypeNames implements DataTypeQueryService {
    private final DataTypeManager dtm;

    TypeNames(DataTypeManager dtm) {
        this.dtm = dtm;
    }

    /** The only type of that name once function definitions are set aside, or null. */
    static DataType preferred(DataTypeManager dtm, String name) {
        List<DataType> matches = new ArrayList<>();
        dtm.findDataTypes(name, matches);
        if (matches.size() > 1) matches.removeIf(dt -> dt instanceof FunctionDefinition);
        return matches.size() == 1 ? matches.getFirst() : null;
    }

    @Override
    public DataType getDataType(String name) {
        return preferred(dtm, name);
    }

    @Override
    public DataType promptForDataType(String name) {
        return preferred(dtm, name);
    }

    @Override
    public List<DataType> findDataTypes(String name, TaskMonitor monitor) {
        DataType match = preferred(dtm, name);
        return match == null ? List.of() : List.of(match);
    }

    @Override
    public List<DataType> getSortedDataTypeList() {
        List<DataType> all = new ArrayList<>();
        dtm.getAllDataTypes(all);
        return all;
    }

    @Override
    public List<CategoryPath> getSortedCategoryPathList() {
        return List.of();
    }

    @Override
    public List<DataType> getDataTypesByPath(DataTypePath path) {
        DataType dt = dtm.getDataType(path);
        return dt == null ? List.of() : List.of(dt);
    }

    @Override
    public DataType getProgramDataTypeByPath(DataTypePath path) {
        return dtm.getDataType(path);
    }
}
